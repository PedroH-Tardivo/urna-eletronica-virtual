/*
Descrição: Programa para usar a urna pelo /dev/urna.
Exemplo: ./urna_cli votar 42 3

Autor: Guilherme Fiuza
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h> //open e O_NONBLOCK
#include <unistd.h>
#include <sys/ioctl.h>
#include "urna_ioctl.h"

#define DISPOSITIVO "/dev/urna"

static void uso(void)
{
	printf("uso: urna_cli <comando>\n");
	printf("  votar ELEITOR CANDIDATO   (candidato 0 = branco)\n");
	printf("  apurar [--nb]\n");
	printf("  abrir | encerrar | zerar\n");
	printf("  candidatos N\n");
	printf("  periodo SEGUNDOS          (0 = sem limite)\n");
	printf("  stats\n");
	printf("  ioctl_invalido            (teste: comando que nao existe)\n");
}

static int abrir_dispositivo(int flags)
{
	int fd = open(DISPOSITIVO, flags);

	if (fd < 0) {
		perror("open " DISPOSITIVO); //as duas strings viram uma só
		exit(1);
	}
	return fd;
}

static int votar(int eleitor, int candidato)
{
	char texto[32];
	int fd, tam;

	fd = abrir_dispositivo(O_WRONLY); //votar só escreve
	tam = snprintf(texto, sizeof(texto), "%d %d\n", eleitor, candidato); //igual ao echo
	if (write(fd, texto, tam) < 0) {
		perror("votar");
		close(fd);
		return 1;
	}
	printf("voto registrado\n");
	close(fd);
	return 0;
}

static int apurar(int sem_esperar)
{
	char buf[256];
	int fd, flags = O_RDONLY;
	ssize_t n;

	if (sem_esperar) //--nb: o read não dorme, dá EAGAIN
		flags |= O_NONBLOCK;
	fd = abrir_dispositivo(flags);

	//Lê até o read devolver 0 (fim) ou -1 (erro)
	while ((n = read(fd, buf, sizeof(buf))) > 0)
		fwrite(buf, 1, n, stdout); //não printf: buf não tem '\0'
	if (n < 0) {
		perror("apurar");
		close(fd);
		return 1;
	}
	close(fd);
	return 0;
}

//Manda um comando ioctl; arg é NULL ou aponta para um int
static int comando(unsigned long cmd, int *arg, const char *nome)
{
	int fd = abrir_dispositivo(O_RDONLY);

	if (ioctl(fd, cmd, arg) < 0) { //sem argumento: arg vai NULL
		perror(nome);
		close(fd);
		return 1;
	}
	printf("%s: ok\n", nome);
	close(fd);
	return 0;
}

static int stats(void)
{
	struct urna_stats s;
	int fd = abrir_dispositivo(O_RDONLY);

	if (ioctl(fd, URNA_GET_STATS, &s) < 0) { //o módulo preenche s
		perror("stats");
		close(fd);
		return 1;
	}
	close(fd);

	printf("aberturas: %llu\n", s.aberturas);
	printf("abertos_agora: %llu\n", s.abertos_agora);
	printf("leituras: %llu\n", s.leituras);
	printf("escritas: %llu\n", s.escritas);
	printf("ioctls: %llu\n", s.ioctls);
	printf("votos_validos: %llu\n", s.votos_validos);
	printf("recusa_formato: %llu\n", s.recusa_formato);
	printf("recusa_fechada: %llu\n", s.recusa_fechada);
	printf("recusa_eleitor: %llu\n", s.recusa_eleitor);
	printf("recusa_candidato: %llu\n", s.recusa_candidato);
	printf("recusa_duplicado: %llu\n", s.recusa_duplicado);
	printf("duracao_ms: %llu\n", s.duracao_ms);
	return 0;
}

int main(int argc, char *argv[])
{
	int n;

	if (argc < 2) {
		uso();
		return 1;
	}

	if (strcmp(argv[1], "votar") == 0 && argc == 4)
		return votar(atoi(argv[2]), atoi(argv[3])); //texto vira 0; o módulo valida
	if (strcmp(argv[1], "apurar") == 0)
		return apurar(argc == 3 && strcmp(argv[2], "--nb") == 0); //1 se veio --nb
	if (strcmp(argv[1], "abrir") == 0)
		return comando(URNA_ABRIR, NULL, "abrir");
	if (strcmp(argv[1], "encerrar") == 0)
		return comando(URNA_ENCERRAR, NULL, "encerrar");
	if (strcmp(argv[1], "zerar") == 0)
		return comando(URNA_ZERAR, NULL, "zerar");
	if (strcmp(argv[1], "candidatos") == 0 && argc == 3) {
		n = atoi(argv[2]);
		return comando(URNA_SET_CANDIDATOS, &n, "candidatos"); //manda o endereço de n
	}
	if (strcmp(argv[1], "periodo") == 0 && argc == 3) {
		n = atoi(argv[2]);
		return comando(URNA_SET_PERIODO, &n, "periodo");
	}
	if (strcmp(argv[1], "stats") == 0)
		return stats();
	if (strcmp(argv[1], "ioctl_invalido") == 0)
		return comando(_IO(URNA_MAGICO, 99), NULL, "ioctl_invalido"); //99 não existe

	uso();
	return 1;
}