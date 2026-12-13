/*
Descrição: Cria o arquivo /proc/urna, que mostra o estado da urna em texto: estado atual,
número de candidatos, contadores de uso, recusas por motivo e, quando a votação não está
aberta, a contagem de votos por candidato. O arquivo é somente leitura (cat /proc/urna).
Enquanto a votação está aberta, a contagem fica escondida para não revelar resultado parcial.

Autor: Leonardo Hideki Gen Sato
*/

#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h> //seq_printf e single_open
#include "urna_internal.h"

//Chamada a cada leitura do /proc/urna: monta o texto que o cat vai mostrar.
//O seq_file cuida de buffer e de ler em pedaços, por isso só usamos seq_printf
static int urna_proc_mostrar(struct seq_file *m, void *v){
    struct urna_stats *s = &urna.stats;
    int i;

    //Pega o lock para os números saírem consistentes
    if (mutex_lock_interruptible(&urna.lock)) return -ERESTARTSYS;

    seq_printf(m, "estado: %s\n", urna_nome_estado(urna.estado));
    seq_printf(m, "candidatos: %d\n", urna.num_candidatos);
    seq_printf(m, "max_eleitores: %d\n", urna.max_eleitores);
    seq_printf(m, "votos_validos: %llu\n", s->votos_validos);
    seq_printf(m, "recusados: formato=%llu fechada=%llu eleitor=%llu candidato=%llu duplicado=%llu\n", s->recusa_formato, s->recusa_fechada, s->recusa_eleitor, s->recusa_candidato, s->recusa_duplicado);
    seq_printf(m, "aberturas: %llu abertos_agora: %llu\n", s->aberturas, s->abertos_agora);
    seq_printf(m, "leituras: %llu escritas: %llu ioctls: %llu\n", s->leituras, s->escritas, s->ioctls);
    seq_printf(m, "duracao_ms: %llu\n", s->duracao_ms);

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

//Chamada no open do /proc/urna. single_open serve para arquivos pequenos em que a função de mostrar gera tudo de uma vez
static int urna_proc_abrir(struct inode *inode, struct file *f)
{
    return single_open(f, urna_proc_mostrar, NULL);
}

//Funções que o kernel chama no /proc/urna. É apenas para leitura, por isso n tem escrita
static const struct proc_ops urna_proc_ops = {
    .proc_open = urna_proc_abrir,
    .proc_read = seq_read,
    .proc_lseek = seq_lseek,
    .proc_release = single_release, //libera o que o single_open alocou
};

//Cria o /proc/urna. Chamada no init do módulo
int urna_proc_criar(void){
    if(!proc_create("urna", 0644, NULL, &urna_proc_ops)) return -ENOMEM;//A permissão de escrita é apenas para o root escrever
    return 0;
}

//Remove o /proc/urna. Chamada no exit do módulo, antes de liberar o resto
void urna_proc_remover(void){
    remove_proc_entry("urna", NULL); //NULL: direto no /proc
}