/*
Descrição: Implementa os comandos de controle de votação (URNA_ABRIR, URNA_ENCERRAR e URNA_ZERAR)
que alteram os estados da urna: Fechada -> Aberta -> Encerrada -> Fechada
A urna só passa para o estado de Fechada após URNA_ZERAR, impedindo que ela possa ser aberta com os
valores da votação anterior, o que afetaria no resultado da nova abertura.

Significado dos erros no padrão POSix:
-ERESTARTSYS: Syscall bloqueada foi interrompida
-EBUSY: Dispositivo já está sendo utilizado
-EINVAL: Parâmetros inválidos
-ENOTTY: Comando não conhecido ou que não tem no driver
-EFAULT: falah ao copiar dados entre kernel e espaço de usuário
Autor: Leonardo Hideki Gen Sato
*/

#include <linux/kernel.h>
#include <linux/bitmap.h>
#include <linux/string.h> //versão do kernel de memset
#include <linux/errno.h>
#include <linux/ktime.h>
#include <linux/mutex.h>
#include <linux/uaccess.h>
#include "urna_internal.h"

//Altera o número de candidatos. Por isso, quemc hama já deve ter pegado o mutex
int urna_mudar_candidatos(int n){
    //A quantidade de candidatos só pode ser alterada com a urna fechada
    if(urna.estado != URNA_FECHADA){
        return -EBUSY;
    }
    if(n < 2 || n > MAX_CANDIDATOS){
        return -EINVAL;
    }

    urna.num_candidatos = n;
    return 0;
}

//Muda o período de votação. Tem que ser chamada com o mutex pego.
int urna_mudar_periodo(int segundos){
    if(urna.estado != URNA_FECHADA) return -EBUSY;
    if(segundos < 0 || segundos > MAX_PERIODO) return -EINVAL;
    urna.periodo_s = segundos;
    return 0;
}

//Confere se o período de votação já acabou e, se acabou, encerra.
//Não usamos timer: toda função que mexe na urna chama esta antes,
//com o mutex pego.
void urna_verifica_prazo(void)
{
	s64 passou_ms;
	if (urna.estado != URNA_ABERTA || urna.periodo_s == 0)
		return;
	passou_ms = ktime_ms_delta(ktime_get(), urna.inicio); //ktime_get: tempo desde o boot
	if (passou_ms >= (s64)urna.periodo_s * 1000) { //s64 antes de multiplicar para não estourar
		urna.estado = URNA_ENCERRADA;
		urna.fim = ktime_add_ms(urna.inicio, (u64)urna.periodo_s * 1000); //prazo exato
		urna.stats.duracao_ms = (u64)urna.periodo_s * 1000;
		pr_info("urna: periodo de votacao acabou\n");
	}
}


long urna_ioctl(struct file *f, unsigned int comando, unsigned long arg){
    struct urna_stats copia; //guarda as estatísticas do momento na pilha do kernel
    int valor = 0;
    long retorno = 0;

    //A cópia vem antes do lock pois, se a página não está na memória, pode acabar dormindo esperando o disco enquanto segura o mutex
    if (comando == URNA_SET_CANDIDATOS || comando == URNA_SET_PERIODO) {
        if(copy_from_user(&valor, (int __user *)arg, sizeof(valor))) return -EFAULT;
    }

    if(mutex_lock_interruptible(&urna.lock)) return -ERESTARTSYS;
    //Contador do número de chamadas (mesmo se for comando inválido)
    urna.stats.ioctls ++;
    urna_verifica_prazo();

    switch (comando){
    case URNA_ABRIR:
    //Só deixa abrir se a urna estiver fechada
        if (urna.estado != URNA_FECHADA){
            retorno = -EBUSY;
            break;
        }

        urna.estado = URNA_ABERTA;
        urna.inicio = ktime_get(); //base do prazo e da duração
        pr_info("urna: votacao aberta\n");
        break;
        
    case URNA_ENCERRAR:
    //Só vai deixar encerrar se a urna estiver aberta
        if(urna.estado != URNA_ABERTA){
            retorno = -EINVAL;
            break;
        }
        
        urna.estado = URNA_ENCERRADA;
        urna.fim = ktime_get();
        urna.stats.duracao_ms = ktime_ms_delta(urna.fim, urna.inicio);
        pr_info("urna: votacao encerrada\n");
        break;

    case URNA_ZERAR:
    //Só não pode zerar durante uma votação pra não apagar os votos
        if(urna.estado == URNA_ABERTA){
            retorno = -EBUSY;
            break;
        }

        //Zera a contagem por candidato e o registro de quem já tinha votado
        //para liberar o voto de novo na próxima votação
        memset(urna.votos, 0, sizeof(urna.votos));
        bitmap_zero(urna.eleitores, urna.max_eleitores);
        urna.estado = URNA_FECHADA;
        pr_info("urna: votos zerados\n");
        break;

    case URNA_SET_CANDIDATOS:
        //Valor copiado do usuário no começo
        retorno = urna_mudar_candidatos(valor);
        break;

    case URNA_SET_PERIODO:
		retorno = urna_mudar_periodo(valor);
		break;

    case URNA_GET_STATS:
        //Copia dos valores dentro do lock para garantir que eles sejam consistentes
        copia = urna.stats;
        break;
    
    default:
        retorno = -ENOTTY;
    }

    mutex_unlock(&urna.lock);

    //Só devolve pro usuário depois de soltar o lock pq a cópia pode dormir
    if(retorno == 0 && comando == URNA_GET_STATS){
        if(copy_to_user((struct urna_stats __user *)arg, &copia, sizeof(copia))) retorno = -EFAULT;
    }

    return retorno;
}
