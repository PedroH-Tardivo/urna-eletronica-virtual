/*
Descrição: Cria o arquivo /proc/urna, que mostra o estado da urna em texto: estado atual,
número de candidatos, contadores de uso, recusas por motivo, período de votação e, quando
a votação não está aberta, a contagem de votos por candidato (cat /proc/urna).
Enquanto a votação está aberta, a contagem fica escondida para não revelar resultado parcial.
O arquivo também aceita escrita, só pelo root:
    echo "candidatos=N" > /proc/urna    muda o número de candidatos (só com a urna fechada)
    echo "periodo=N" > /proc/urna       muda o período de votação em segundos (só com a urna fechada)
    echo "zerar_stats" > /proc/urna     zera os contadores de uso

Autor: Leonardo Hideki Gen Sato
*/

#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h> //seq_printf e single_open
#include <linux/string.h>   //memset e sysfs_streq
#include <linux/uaccess.h>  //copy_from_user
#include "urna_internal.h"

/*
Chamada a cada leitura do /proc/urna: monta o texto que o cat vai mostrar.
O seq_file cuida de buffer e de ler em pedaços, por isso só usamos seq_printf
Entrada: m - seq_file onde o texto é escrito
         v - não usado (usado só por arquivos com vários registros)
Saída: 0 se deu certo, -ERESTARTSYS se um sinal interrompeu a espera pelo mutex
*/
static int urna_proc_mostrar(struct seq_file *m, void *v){
    struct urna_stats *s = &urna.stats;
    s64 falta_ms;
    long long restante = 0;
    int i;

    //Pega o lock para os números saírem consistentes
    if (mutex_lock_interruptible(&urna.lock)) return -ERESTARTSYS;

    urna_verifica_prazo();
	//Quanto falta para acabar o período, arredondado para cima
	if (urna.estado == URNA_ABERTA && urna.periodo_s > 0) {
		falta_ms = (s64)urna.periodo_s * 1000 - ktime_ms_delta(ktime_get(), urna.inicio);
		restante = (falta_ms + 999) / 1000; //+999: arredonda para cima
	}

    //Uma informação por linha, no formato "nome: valor"
    seq_printf(m, "estado: %s\n", urna_nome_estado(urna.estado));
    seq_printf(m, "candidatos: %d\n", urna.num_candidatos);
    seq_printf(m, "max_eleitores: %d\n", urna.max_eleitores);
    seq_printf(m, "votos_validos: %llu\n", s->votos_validos);
    seq_printf(m, "recusados: formato=%llu fechada=%llu eleitor=%llu candidato=%llu duplicado=%llu\n", s->recusa_formato, s->recusa_fechada, s->recusa_eleitor, s->recusa_candidato, s->recusa_duplicado);
    seq_printf(m, "aberturas: %llu abertos_agora: %llu\n", s->aberturas, s->abertos_agora);
    seq_printf(m, "leituras: %llu escritas: %llu ioctls: %llu\n", s->leituras, s->escritas, s->ioctls);
    seq_printf(m, "duracao_ms: %llu\n", s->duracao_ms);
    seq_printf(m, "periodo_s: %d tempo_restante_s: %lld\n", urna.periodo_s, restante);

    //Só mostra o resultado com a urna fora de votação para não vazar a apuração parcial.
    //Posição 0 é o branco e de 1 até o N são os candidatos
    if(urna.estado != URNA_ABERTA){
        seq_printf(m, "votos: branco=%lu", urna.votos[0]);
        for (i = 1; i <= urna.num_candidatos; i++) seq_printf(m, " c%d=%lu", i, urna.votos[i]);
        seq_putc(m, '\n');
    }

    mutex_unlock(&urna.lock);
    return 0;
}

/*
Configuração, um comando por vez:
echo candidatos=5 > /proc/urna
echo periodo=60 > /proc/urna
echo zerar_stats > /proc/urna
Entrada: f - arquivo aberto (não usado)
         buf - texto escrito pelo usuário
         n - tamanho do texto
         pos - posição no arquivo (não usada)
Saída: n se o comando foi aceito, -EINVAL comando ou valor inválido,
       -EBUSY urna não está FECHADA, -EFAULT buf inválido, -ERESTARTSYS sinal na espera
*/
static ssize_t urna_proc_escrever(struct file *f, const char __user *buf, size_t n, loff_t *pos){
    char texto[32];
    unsigned long long abertos;
    int valor;
    ssize_t ret = n;

    //Rejeita vazio e textos grandes demais (precisa sobrar espaço para o '\0')
    if(n == 0 || n >= sizeof(texto)) return -EINVAL;
    //Copia antes de pegar o lock, pois copy_from_user pode dormir
    if(copy_from_user(texto, buf, n)) return -EFAULT;
    texto[n] = '\0'; //o texto vindo do usuário não tem '\0'

    if(mutex_lock_interruptible(&urna.lock)) return -ERESTARTSYS;
    urna_verifica_prazo();

    //Descobre qual comando foi escrito
    if(sscanf(texto, "candidatos=%d", &valor) == 1){
        //A função valida estado e limites. Em sucesso, devolve n para o write terminar certo
        ret = urna_mudar_candidatos(valor);
        if (ret == 0) ret = n;
    } else if (sscanf(texto, "periodo=%d", &valor) == 1) {
		//Mesma ideia do candidatos=N, com a função do período
		ret = urna_mudar_periodo(valor);
		if (ret == 0)
			ret = n;
    } else if (sysfs_streq(texto, "zerar_stats")){ //sysfs_streq ignora o '\n' do echo
        //abertos_agora não é um contador de histórico: é quantos arquivos estão abertos agora.
        //Zerar ele faria o release descontar abaixo de zero, por isso é preservado
        abertos = urna.stats.abertos_agora;
        memset(&urna.stats, 0, sizeof(urna.stats));
        urna.stats.abertos_agora = abertos;
    } else{
        //Nenhum comando conhecido
        ret = -EINVAL;
    }

    mutex_unlock(&urna.lock);
    return ret;
}

/*
Chamada no open do /proc/urna. single_open serve para arquivos pequenos em que a função de mostrar gera tudo de uma vez
Entrada: inode - inode do /proc/urna (não usado)
         f - arquivo que está sendo aberto
Saída: 0 se deu certo ou -ENOMEM se não conseguiu alocar o buffer
*/
static int urna_proc_abrir(struct inode *inode, struct file *f)
{
    return single_open(f, urna_proc_mostrar, NULL);
}

//Funções que o kernel chama no /proc/urna (proc_ops, e não file_operations, desde o kernel 5.6)
static const struct proc_ops urna_proc_ops = {
    .proc_open = urna_proc_abrir,
    .proc_read = seq_read,
    .proc_write = urna_proc_escrever,
    .proc_lseek = seq_lseek,
    .proc_release = single_release, //libera o que o single_open alocou
};

/*
Cria o /proc/urna. Chamada no init do módulo
Entrada: nenhuma
Saída: 0 se criou, -ENOMEM se o proc_create falhou
*/
int urna_proc_criar(void){
    //0644: todos leem, só o root escreve
    if(!proc_create("urna", 0644, NULL, &urna_proc_ops)) return -ENOMEM;
    return 0;
}

/*
Remove o /proc/urna. Chamada no exit do módulo, antes de liberar o resto
Entrada: nenhuma
Saída: nenhuma
*/
void urna_proc_remover(void){
    remove_proc_entry("urna", NULL); //NULL: direto no /proc
}
