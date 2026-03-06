obj -m += ktimer.o

ktimer-y := user_iface.o timestamp.obj

KDIR := /lib/modules/$(shell uname -r)/build

all:
	make -c $(KDIR) M=$(shell pwd) modules

clean:
	make -c $(KDIR) $(shell pwd) clean
