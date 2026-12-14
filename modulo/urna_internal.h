/*
Descrição: Estado interno da urna eletrônica. Define a struct da urna, os estados
e as funções compartilhadas entre os arquivos do módulo.
Só o módulo inclui este arquivo; os programas de usuário enxergam apenas o urna_ioctl.h.

Autor: Pedro Tardivo
*/

#ifndef URNA_INTERNAL_H
#define URNA_INTERNAL_H

#include <linux/fs.h>     //struct file, struct inode, dev_t
#include <linux/cdev.h>   //struct cdev (char device)
#include <linux/device.h> //struct class e struct device (para o udev criar o /dev/urna)
#include <linux/mutex.h>  //struct mutex
#include <linux/ktime.h>  //ktime_t, usado para medir o tempo da votação
#include "urna_ioctl.h"

#define MAX_CANDIDATOS 10 //tamanho fixo do vetor de votos
#define MAX_PERIODO 86400 //maior período aceito: 1 dia em segundos

//Estados da urna. Transições:
//  FECHADA --URNA_ABRIR--> ABERTA --URNA_ENCERRAR ou fim do período--> ENCERRADA
//  ENCERRADA --URNA_ZERAR--> FECHADA
enum urna_estado {
	URNA_FECHADA,   //esperando abrir; só aqui dá para mudar candidatos e período
	URNA_ABERTA,    //recebendo votos; resultado escondido
	URNA_ENCERRADA, //não recebe mais votos; resultado liberado
};

//Tudo que o módulo guarda sobre a urna fica nesta struct.
//Qualquer acesso aos campos de votação e estatística tem que ser feito com o lock pego
struct urna {
	enum urna_estado estado;
	int num_candidatos;
	unsigned long votos[MAX_CANDIDATOS + 1];  //votos[0] = brancos
	unsigned long *eleitores;                 //bitmap, 1 bit por eleitor
	int max_eleitores;
	struct mutex lock;                        //protege todos os campos
	struct urna_stats stats;
	ktime_t inicio;                           //quando abriu
	ktime_t fim;                              //quando encerrou
	int periodo_s;							  //duração máxima (se for 0 significa que é sem limite)

	//O que o init cria e o exit destrói
	dev_t devnum;                 //número do dispositivo (major + minor)
	struct cdev cdev;             //liga o devnum às funções do urna_fops
	struct class *classe;         //aparece em /sys/class/urna
	struct device *dispositivo;   //faz o udev criar o /dev/urna
};

//A urna é uma só, definida no urna_main.c
extern struct urna urna;

/*
Converte o estado da urna em texto, para o read e o /proc.
Entrada: e - estado da urna
Saída: "ABERTA", "ENCERRADA" ou "FECHADA"
*/
static inline const char *urna_nome_estado(enum urna_estado e)
{
	if (e == URNA_ABERTA)
		return "ABERTA";
	if (e == URNA_ENCERRADA)
		return "ENCERRADA";
	return "FECHADA";
}

//Funções do urna_ctl.c
long urna_ioctl(struct file *f, unsigned int cmd, unsigned long arg);
int urna_mudar_candidatos(int n);
int urna_mudar_periodo(int segundos);
void urna_verifica_prazo(void);

//Funções do urna_proc.c
int urna_proc_criar(void);
void urna_proc_remover(void);

#endif
