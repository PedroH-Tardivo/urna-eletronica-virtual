/*
Descrição: Teste de carga com vários processos votando ao mesmo tempo.
Exemplo: ./urna_stress 4 25000

Autor: Guilherme Fiuza
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include "urna_ioctl.h"

#define DISPOSITIVO "/dev/urna"

/* cada filho vota com os eleitores p*v+1 ate p*v+v, sem repetir com os outros */
static void filho(int p, int v)
{
	char texto[32];
	int fd, i, tam, erros = 0;

	fd = open(DISPOSITIVO, O_WRONLY);
	if (fd < 0) {
		perror("filho: open");
		exit(1);
	}
	for (i = 1; i <= v; i++) {
		int eleitor = p * v + i;
		int candidato = i % 3 + 1;

		tam = snprintf(texto, sizeof(texto), "%d %d\n", eleitor, candidato);
		if (write(fd, texto, tam) != tam)
			erros++;
	}
	close(fd);
	exit(erros > 0 ? 1 : 0);
}

int main(int argc, char *argv[])
{
	int procs = 4, votos = 25000;
	int fd, p, status, falhou = 0;

	if (argc == 3) {
		procs = atoi(argv[1]);
		votos = atoi(argv[2]);
	}

	fd = open(DISPOSITIVO, O_RDWR);
	if (fd < 0) {
		perror("open");
		return 1;
	}

	/* comeca do zero: encerra se estava aberta, zera e abre */
	ioctl(fd, URNA_ENCERRAR);
	if (ioctl(fd, URNA_ZERAR) < 0 || ioctl(fd, URNA_ABRIR) < 0) {
		perror("zerar/abrir");
		return 1;
	}

	printf("%d processos x %d votos = %d votos\n", procs, votos, procs * votos);
	/* esvazia o buffer do printf antes do fork, senao cada filho imprime de novo */
	fflush(stdout);
	for (p = 0; p < procs; p++) {
		pid_t pid = fork();

		if (pid < 0) {
			perror("fork");
			return 1;
		}
		if (pid == 0)
			filho(p, votos);   /* o filho nunca volta daqui */
	}

	/* o pai espera todos os filhos */
	for (p = 0; p < procs; p++) {
		wait(&status);
		if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
			falhou = 1;
	}

	ioctl(fd, URNA_ENCERRAR);
	close(fd);

	if (falhou) {
		printf("FALHOU: algum filho teve voto recusado\n");
		return 1;
	}
	printf("OK\n");
	return 0;
}