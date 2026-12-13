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
Autor: Leonardo Hideki Gen Sato
*/

#include <linux/kernel.h>
#include <linux/bitmap.h>
#include <linux/string.h> //versão do kernel de memset
#include <linux/errno.h>
#include <linux/ktime.h>
#include <linux/mutex.h>
#include "urna_internal.h"

long urna_ioctl(struct file *f, unsigned int comando, unsigned long arg){
    long retorno = 0;

    if(mutex_lock_interruptible(&urna.lock)) return -ERESTARTSYS;
    //Contador do número de chamadas (mesmo se for comando inválido)
    urna.stats.ioctls ++;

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
    
    default:
        retorno = -ENOTTY;
    }

    mutex_unlock(&urna.lock);
    return retorno;
}
