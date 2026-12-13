/*
Descrição: Interface ioctl da urna eletrônica. Define os comandos de controle,
constantes e estrutura de estatísticas trocadas entre o módulo e os programas de usuário.

Autor: Leonardo Hideki Gen Sato
*/

#ifndef URNA_IOCTL_H
#define URNA_IOCTL_H

#if defined(__KERNEL__) || defined(MODULE)
#include <linux/ioctl.h>
#else
#include <sys/ioctl.h>
#endif

#define URNA_MAGICO 'U' //número 85 (código ASCII)

//Estatísticas de uso devolvidas pelo URNA_GET_STATS

struct urna_stats{
    //Quantidade de opens
    unsigned long long aberturas;
    //Quantidade de opens - releases
    unsigned long long abertos_agora;
    //Contadores das recusas
    unsigned long long leituras;
    unsigned long long escritas;
    unsigned long long ioctls;
    unsigned long long votos_validos;
    //Recusas de voto
    unsigned long long recusa_formato;
    unsigned long long recusa_fechada;
    unsigned long long recusa_eleitor;
    unsigned long long recusa_candidato;
    unsigned long long recusa_duplicado;
    //Período de votação aberta da urna
    unsigned long long duracao_ms;
};

#define URNA_ABRIR _IO(URNA_MAGICO, 1)
#define URNA_ENCERRAR _IO(URNA_MAGICO, 2)
#define URNA_ZERAR _IO(URNA_MAGICO, 3)
#define URNA_SET_CANDIDATOS _IOW(URNA_MAGICO, 4, int)
#define URNA_GET_STATS _IOR(URNA_MAGICO, 5, struct urna_stats)
#define URNA_SET_PERIODO _IOW(URNA_MAGICO, 6, int)

#endif
