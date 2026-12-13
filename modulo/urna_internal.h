/*
Descrição: Estado interno da urna eletrônica. Define a struct da urna, os estados
e as funções compartilhadas entre os arquivos do módulo.

Autor: Pedro Tardivo
*/

#ifndef URNA_INTERNAL_H
#define URNA_INTERNAL_H

#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/ktime.h>
#include "urna_ioctl.h"

#define MAX_CANDIDATOS 10
#define MAX_PERIODO 86400

enum urna_estado {
	URNA_FECHADA,
	URNA_ABERTA,
	URNA_ENCERRADA,
};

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
	dev_t devnum;
	struct cdev cdev;
	struct class *classe;
	struct device *dispositivo;
};

//A urna é uma só, definida no urna_main.c
extern struct urna urna;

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
