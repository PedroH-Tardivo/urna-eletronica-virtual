/*
Descrição: Programa para usar a urna pelo /dev/urna.
Cada comando abre o /dev/urna, faz uma operação (write, read ou ioctl) e fecha.
Exemplo: ./urna_cli votar 42 3
Comandos: votar, apurar, abrir, encerrar, zerar, candidatos, periodo, stats e ioctl_invalido
(a lista completa aparece rodando ./urna_cli sem argumentos).

Autor: Guilherme Fiuza
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>      //open e O_RDONLY/O_WRONLY
#include <unistd.h>     //read, write e close
#include <sys/ioctl.h>  //ioctl
#include "urna_ioctl.h" //comandos URNA_* e struct urna_stats, os mesmos do módulo

#define DISPOSITIVO "/dev/urna"

/*
Mostra como usar o programa.
Entrada: nenhuma
Saída: nenhuma (escreve na tela)
*/
static void uso(void)
{
	printf("uso: urna_cli <comando>\n");
	printf("  votar ELEITOR CANDIDATO   (candidato 0 = branco)\n");
	printf("  apurar\n");
	printf("  abrir | encerrar | zerar\n");
	printf("  candidatos N\n");
	printf("  periodo SEGUNDOS          (0 = sem limite)\n");
	printf("  stats\n");
	printf("  ioctl_invalido            (teste: comando que nao existe)\n");
}

/*
Abre o /dev/urna. Se não conseguir (módulo não carregado ou sem permissão),
mostra o erro e termina o programa.
Entrada: flags - modo de abertura (O_RDONLY, O_WRONLY ou O_RDWR)
Saída: descritor de arquivo do /dev/urna
*/
static int abrir_dispositivo(int flags)
{
	int fd = open(DISPOSITIVO, flags);

	if (fd < 0) {
		perror("open " DISPOSITIVO); //as duas strings viram uma só
		exit(1);
	}
	return fd;
}

/*
Registra um voto escrevendo "ELEITOR CANDIDATO" no /dev/urna.
Entrada: eleitor - número do eleitor
         candidato - número do candidato (0 = branco)
Saída: 0 se o voto foi registrado, 1 se o módulo recusou (o motivo sai no perror)
*/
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

/*
Lê a apuração do /dev/urna e mostra na tela (igual ao cat /dev/urna).
Entrada: nenhuma
Saída: 0 se leu tudo, 1 se o read deu erro
*/
static int apurar(void)
{
	char buf[256];
	int fd;
	ssize_t n;

	fd = abrir_dispositivo(O_RDONLY);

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

/*
Manda um comando ioctl; arg é NULL ou aponta para um int
Entrada: cmd - comando URNA_* do urna_ioctl.h
         arg - NULL nos comandos sem argumento, ou endereço do int que vai para o módulo
         nome - nome do comando, usado nas mensagens
Saída: 0 se o módulo aceitou, 1 se recusou (o motivo sai no perror)
*/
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

/*
Pede as estatísticas ao módulo (URNA_GET_STATS) e mostra cada campo.
Entrada: nenhuma
Saída: 0 se deu certo, 1 se o ioctl falhou
*/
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

/*
Lê o comando da linha de comando e chama a função certa.
Entrada: argc - quantidade de argumentos
         argv - argv[1] é o comando e os seguintes são os valores dele
Saída: 0 se o comando deu certo, 1 se deu erro ou o comando é inválido
*/
int main(int argc, char *argv[])
{
	int n;

	if (argc < 2) {
		uso();
		return 1;
	}

	//Um if por comando; o número de argumentos também é conferido
	if (strcmp(argv[1], "votar") == 0 && argc == 4)
		return votar(atoi(argv[2]), atoi(argv[3])); //texto vira 0; o módulo valida
	if (strcmp(argv[1], "apurar") == 0)
		return apurar();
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

	//Comando desconhecido ou com argumentos faltando
	uso();
	return 1;
}
