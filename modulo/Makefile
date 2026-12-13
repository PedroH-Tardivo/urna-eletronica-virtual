obj-m := urna.o
urna-objs := urna_main.o urna_ctl.o urna_proc.o
ccflags-y := -I$(src)/../include

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
