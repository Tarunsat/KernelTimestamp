# Bug fixes from the original:
#
#  1. "obj -m" → "obj-m"   (space makes it an undefined Make variable, not a kernel obj flag)
#  2. "timestamp.obj" → "timestamp.o"  (.obj is MSVC/Windows; Linux kernel uses .o)
#  3. "make -c" → "make -C"  (lowercase -c means "run shell command"; uppercase -C means "change directory")
#  4. clean target had missing M= argument (kbuild needs it to find the module source)

# Tell kbuild we are building a loadable module named ktimer.ko
obj-m += Modbus_timestamp.o

# Modbus_timestamp.ko is built from TWO object files linked together.
# The kernel build system compiles each .c to a .o, then links them.
Modbus_timestamp-y := user_iface.o timestamp.o

# KDIR: path to the running kernel's build tree.
# $(shell uname -r) expands to e.g. "6.8.0-40-generic"
# /lib/modules/<version>/build is a symlink to the kernel headers + Makefiles.
KDIR := /lib/modules/$(shell uname -r)/build

all:
	# -C $(KDIR): change to the kernel build directory (runs the kernel's top Makefile)
	# M=$(shell pwd): tells kbuild where OUR module source lives (current directory)
	# modules: the kbuild target that compiles external modules
	make -C $(KDIR) M=$(shell pwd) modules

clean:
	# Same flags, but "clean" target removes all build artifacts
	make -C $(KDIR) M=$(shell pwd) clean
