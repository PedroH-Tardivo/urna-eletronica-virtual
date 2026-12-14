/*
Descrição: Interface ioctl da urna eletrônica. Define os comandos de controle,
constantes e estrutura de estatísticas trocadas entre o módulo e os programas de usuário.
Este arquivo é incluído dos dois lados: pelo módulo (urna_main.c, urna_ctl.c, urna_proc.c)
e pelos programas de usuário (urna_cli.c, urna_stress.c). Por isso os dois lados usam
exatamente os mesmos números de comando e o mesmo formato da struct urna_stats.

Autor: Leonardo Hideki Gen Sato
*/

#ifndef URNA_IOCTL_H
#define URNA_IOCTL_H

//O kernel e o espaço de usuário têm cabeçalhos diferentes para as macros _IO, _IOR e _IOW.
//__KERNEL__ e MODULE só existem quando o arquivo é compilado como parte do módulo
#if defined(__KERNEL__) || defined(MODULE)
#include <linux/ioctl.h>
#else
#include <sys/ioctl.h>
#endif

//Número "mágico" da urna: entra em todos os comandos para diferenciar os ioctl
//da urna dos ioctl de outros drivers
#define URNA_MAGICO 'U' //número 85 (código ASCII)

//Estatísticas de uso devolvidas pelo URNA_GET_STATS (e mostradas no /proc/urna).
//Todos os campos são unsigned long long (64 bits) para ter o mesmo tamanho no kernel
//e no programa de usuário e não estourar com muitos votos

struct urna_stats{
    //Quantidade de opens
    unsigned long long aberturas;
    //Quantidade de opens - releases
    unsigned long long abertos_agora;
    //Contadores de operações: quantos read, write e ioctl chegaram no /dev/urna
    unsigned long long leituras;
    unsigned long long escritas;
    unsigned long long ioctls;
    //Votos aceitos (escritas que passaram em todas as validações)
    unsigned long long votos_validos;
    //Recusas de voto, uma por motivo
    unsigned long long recusa_formato;    //texto que não é "ELEITOR CANDIDATO"
    unsigned long long recusa_fechada;    //urna não estava ABERTA
    unsigned long long recusa_eleitor;    //eleitor fora de 1..max_eleitores
    unsigned long long recusa_candidato;  //candidato fora de 0..num_candidatos
    unsigned long long recusa_duplicado;  //eleitor que já tinha votado
    //Período de votação aberta da urna
    unsigned long long duracao_ms;
};

//Comandos ioctl. As macros juntam o número mágico, o número do comando,
//a direção da cópia e o tamanho do argumento em um único número:
//  _IO  - comando sem argumento
//  _IOW - o usuário escreve (manda) um valor para o kernel
//  _IOR - o usuário lê (recebe) um valor do kernel
#define URNA_ABRIR _IO(URNA_MAGICO, 1)                         //FECHADA -> ABERTA
#define URNA_ENCERRAR _IO(URNA_MAGICO, 2)                      //ABERTA -> ENCERRADA
#define URNA_ZERAR _IO(URNA_MAGICO, 3)                         //apaga os votos e volta para FECHADA
#define URNA_SET_CANDIDATOS _IOW(URNA_MAGICO, 4, int)          //muda o número de candidatos (2 a 10)
#define URNA_GET_STATS _IOR(URNA_MAGICO, 5, struct urna_stats) //copia as estatísticas para o usuário
#define URNA_SET_PERIODO _IOW(URNA_MAGICO, 6, int)             //duração da votação em segundos (0 = sem limite)

#endif
