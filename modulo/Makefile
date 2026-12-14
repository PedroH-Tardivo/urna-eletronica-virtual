# Descrição: Compila o módulo urna.ko a partir de urna_main.c, urna_ctl.c e urna_proc.c,
# usando o sistema de build do kernel que está rodando (pasta build dos headers).
#   make        compila e gera urna.ko
#   make clean  apaga os arquivos gerados
#
# Autor: Pedro Tardivo

# Nome do módulo final: urna.ko
obj-m := urna.o
#Arquivos que formam o urna.ko
urna-objs := urna_main.o urna_ctl.o urna_proc.o
#Pasta do urna_ioctl.h
ccflags-y := -I$(src)/../include

#Headers do kernel que está rodando agora
KDIR := /lib/modules/$(shell uname -r)/build

#Chama o Makefile do kernel, que volta nesta pasta (M=) e compila o módulo
all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
