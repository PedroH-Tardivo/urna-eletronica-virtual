CFLAGS = -Wall -I../include

all: urna_cli urna_stress

urna_cli: urna_cli.c ../include/urna_ioctl.h
	gcc $(CFLAGS) -o urna_cli urna_cli.c

urna_stress: urna_stress.c ../include/urna_ioctl.h
	gcc $(CFLAGS) -o urna_stress urna_stress.c

clean:
	rm -f urna_cli urna_stress