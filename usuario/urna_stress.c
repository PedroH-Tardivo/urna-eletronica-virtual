/*
Descrição: Teste de carga que confere o total de votos pela apuração e pelas estatísticas.
Cria vários processos filhos (fork) que votam ao mesmo tempo no /dev/urna, cada um com
eleitores diferentes. Se o mutex do módulo funciona, nenhum voto se perde e o total
apurado é exatamente processos x votos.
Exemplo: ./urna_stress 4 25000
Sem argumentos usa 4 processos e 25000 votos por processo.

Autor: Guilherme Fiuza
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>   //wait e as macros WIFEXITED/WEXITSTATUS
#include "urna_ioctl.h"

#define DISPOSITIVO "/dev/urna"

/*
cada filho vota com os eleitores p*v+1 ate p*v+v, sem repetir com os outros
Entrada: p - número do filho (0, 1, 2, ...)
         v - quantos votos este filho manda
Saída: não volta; termina o processo com exit(0) se todos os votos foram aceitos
       ou exit(1) se algum foi recusado
*/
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
		int candidato = i % 3 + 1; /* espalha os votos entre os candidatos 1, 2 e 3 */

		tam = snprintf(texto, sizeof(texto), "%d %d\n", eleitor, candidato);
		if (write(fd, texto, tam) != tam)
			erros++;
	}
	close(fd);
	exit(erros > 0 ? 1 : 0);
}

/*
le a apuracao e devolve o numero que vem depois de "TOTAL: "
Entrada: nenhuma
Saída: total de votos da apuração, ou -1 se não conseguiu ler
*/
static long ler_total(void)
{
	char buf[1024];
	char *p;
	ssize_t n;
	int fd;

	fd = open(DISPOSITIVO, O_RDONLY);
	if (fd < 0)
		return -1;
	n = read(fd, buf, sizeof(buf) - 1); /* -1: sobra lugar para o '\0' */
	close(fd);
	if (n <= 0)
		return -1;
	buf[n] = '\0';
	p = strstr(buf, "TOTAL: ");
	if (p == NULL)
		return -1;
	return atol(p + 7); /* 7 = tamanho de "TOTAL: " */
}

/*
Prepara a urna, cria os filhos, espera todos e confere o resultado.
Entrada: argc - quantidade de argumentos
         argv - argv[1] = número de processos, argv[2] = votos por processo (opcionais)
Saída: 0 se o total bateu (imprime OK), 1 se não bateu ou deu erro (imprime FALHOU)
*/
int main(int argc, char *argv[])
{
	int procs = 4, votos = 25000;
	int fd, p, status, falhou = 0;
	struct urna_stats antes, depois;
	long total, esperado;
	unsigned long long validos;

	if (argc == 3) {
		procs = atoi(argv[1]);
		votos = atoi(argv[2]);
	}
	esperado = (long)procs * votos;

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
	/* guarda as estatisticas de antes: o ZERAR nao zera os contadores */
	ioctl(fd, URNA_GET_STATS, &antes);

	printf("%d processos x %d votos = %ld votos\n", procs, votos, esperado);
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

	/* encerra para a apuracao mostrar o resultado */
	ioctl(fd, URNA_ENCERRAR);
	ioctl(fd, URNA_GET_STATS, &depois);
	close(fd);

	/* confere por dois caminhos: a apuracao (read) e as estatisticas (ioctl) */
	total = ler_total();
	validos = depois.votos_validos - antes.votos_validos;
	printf("TOTAL na apuracao: %ld\n", total);
	printf("votos_validos novos: %llu\n", validos);

	if (falhou)
		printf("algum filho teve voto recusado\n");
	if (falhou || total != esperado || validos != (unsigned long long)esperado) {
		printf("FALHOU\n");
		return 1;
	}
	printf("OK\n");
	return 0;
}
