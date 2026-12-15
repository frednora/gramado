# ke/
# Compile all the files and create ar_ke.o
# Created by Fred Nora.

# Makefile for the kernel executive support.
# It handles the thread stuff, just like,
# dispaching, scheduling, tasswitching.
# It handles the process stuff.
# It also handles the system initialization

#bugbug: Ugly 
INCLUDE = ../../include

AS	= as
LD	= ld
CC	= gcc
AR	= ar
MAKE	= make
NASM	= nasm
OBJCOPY	= objcopy
OBJDUMP	= objdump
PYTHON	= python
PYTHON2	= python2
PYTHON3	= python3


# test: gramado 64bit
# See: https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html
CFLAGS := \
	-Wall \
	-Wundef \
	-Wmissing-prototypes \
	-Wno-uninitialized \
	-Wno-format-security \
	-Wno-trigraphs \
	-Werror=strict-prototypes \
	-Werror=implicit-function-declaration \
	-Werror=implicit-int \
	-Werror=return-type \
	-std=gnu89 \
	-m64 \
	-s \
	-static \
	-fcommon \
	-fgnu89-inline \
	-finline-functions \
	-fshort-wchar \
	-ffreestanding \
	-fleading-underscore \
	-fstrict-overflow \
	-nostdlib \
	-nodefaultlibs \
	-nostdinc \
	-fno-builtin \
	-fno-stack-protector \
	-fno-strict-aliasing \
	-fno-PIE \
	-fno-pie \
	-fno-omit-frame-pointer \
	-fno-optimize-sibling-calls    

# Internal files
# Used to build the kernel.
KERNEL_INCLUDE := -I $(INCLUDE)

# See: https://linux.die.net/man/1/ld
# -s --strip-all:   Omit all symbol information from the output file.
# -x --discard-all: Delete all local symbols.
# -M --print-map:   Print a link map to the standard output.
# LDFLAGS := -m elf_x86_64 -static
LDFLAGS := -m elf_x86_64 -s -x -static  

# Scheduler: (sched/)
# Decides who gets the CPU. It’s the policy, the arbiter of time.
# Dispacher: (disp/) 
# Actually hands over the CPU. It’s the mechanism, the gear teeth grinding.

OBJS = sinit.o    

all:

	$(CC) -c sinit.c  $(KERNEL_INCLUDE) $(CFLAGS) -o sinit.o

#--------
# Link it
# Kernel Execution Environment
# ps: (Ugly path)

	$(LD) -r -o sysinit.o  $(OBJS)
	cp sysinit.o ../../
	rm *.o

clean:
	rm *.o

