/*
Descrição: Programa para usar a urna pelo /dev/urna.
Exemplo: ./urna_cli votar 42 3

Autor: Guilherme Fiuza
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "urna_ioctl.h"

#define DISPOSITIVO "/dev/urna"

static void uso(void)
{
	printf("uso: urna_cli <comando>\n");
	printf("  votar ELEITOR CANDIDATO   (candidato 0 = branco)\n");
	printf("  apurar [--nb]\n");
}

static int abrir_dispositivo(int flags)
{
	int fd = open(DISPOSITIVO, flags);

	if (fd < 0) {
		perror("open " DISPOSITIVO);
		exit(1);
	}
	return fd;
}

static int votar(int eleitor, int candidato)
{
	char texto[32];
	int fd, tam;

	fd = abrir_dispositivo(O_WRONLY);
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
		fwrite(buf, 1, n, stdout);
	if (n < 0) {
		perror("apurar");
		close(fd);
		return 1;
	}
	close(fd);
	return 0;
}

int main(int argc, char *argv[])
{
	if (argc < 2) {
		uso();
		return 1;
	}

	if (strcmp(argv[1], "votar") == 0 && argc == 4)
		return votar(atoi(argv[2]), atoi(argv[3])); //texto vira 0; o módulo valida
	if (strcmp(argv[1], "apurar") == 0)
		return apurar(argc == 3 && strcmp(argv[2], "--nb") == 0);

	uso();
	return 1;
}
