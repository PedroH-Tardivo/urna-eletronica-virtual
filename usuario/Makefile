CFLAGS = -Wall -I../include

all: urna_cli

urna_cli: urna_cli.c ../include/urna_ioctl.h
	gcc $(CFLAGS) -o urna_cli urna_cli.c

clean:
	rm -f urna_cli
