# Descrição: Compila os programas de usuário urna_cli e urna_stress.
#   make        compila os dois
#   make clean  apaga os executáveis
#
# Autor: Guilherme Fiuza

# -Wall: mostra todos os avisos; -I: pasta do urna_ioctl.h
CFLAGS = -Wall -I../include

all: urna_cli urna_stress

#Recompila se o .c ou o cabeçalho do ioctl mudar
urna_cli: urna_cli.c ../include/urna_ioctl.h
	gcc $(CFLAGS) -o urna_cli urna_cli.c

urna_stress: urna_stress.c ../include/urna_ioctl.h
	gcc $(CFLAGS) -o urna_stress urna_stress.c

clean:
	rm -f urna_cli urna_stress