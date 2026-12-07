# Compile all the files and create chardev.o
# Makefile for the kernel device drivers.


INCLUDE = ../../include

AS	= as
LD	= ld
CC	= gcc
AR	= ar
MAKE	= make
NASM	= nasm
OBJCOPY	= objcopy
OBJDUMP	= objdump
LEX	= flex
YACC	= bison
PERL	= perl
PYTHON	= python
PYTHON2	= python2
PYTHON3	= python3
RUBY	= ruby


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

# Objects
OBJS = \
bldisp.o qemudisp.o display.o \
tty.o console.o pty.o \
i8042.o kbdmaps.o mapabnt2.o ps2khw.o ps2mhw.o ps2kbd.o ps2mouse.o \
serial.o    


all:

	$(CC) -c console/console.c  $(KERNEL_INCLUDE) $(CFLAGS) -o console.o 

# bl display device
	$(CC) -c display/bldisp/bldisp.c  \
$(KERNEL_INCLUDE) $(CFLAGS) -o bldisp.o


# qemu display device
	$(CC) -c display/qemudisp/qemudisp.c  \
$(KERNEL_INCLUDE) $(CFLAGS) -o qemudisp.o


	$(CC) -c display/display.c  $(KERNEL_INCLUDE) $(CFLAGS) -o display.o

# hw support (The pluggable device drivers per se)
	$(CC) -c i8042/ps2khw/ps2khw.c  $(KERNEL_INCLUDE) $(CFLAGS) -o ps2khw.o
	$(CC) -c i8042/ps2mhw/ps2mhw.c  $(KERNEL_INCLUDE) $(CFLAGS) -o ps2mhw.o

# interfaces
	$(CC) -c i8042/ps2kbd.c    $(KERNEL_INCLUDE) $(CFLAGS) -o ps2kbd.o
	$(CC) -c i8042/ps2mouse.c  $(KERNEL_INCLUDE) $(CFLAGS) -o ps2mouse.o

# i8042 (PS/2)
	$(CC) -c i8042/i8042.c    $(KERNEL_INCLUDE) $(CFLAGS) -o i8042.o

# Keyboard maps
	$(CC) -c kbdmaps/kbdmaps.c  $(KERNEL_INCLUDE) $(CFLAGS) -o kbdmaps.o
	$(CC) -c kbdmaps/ptbr/mapabnt2.c  $(KERNEL_INCLUDE) $(CFLAGS) -o mapabnt2.o
# ...


# serial
	$(CC) -c serial/serial.c  $(KERNEL_INCLUDE) $(CFLAGS) -o serial.o

# tty
	$(CC) -c tty/tty.c  $(KERNEL_INCLUDE) $(CFLAGS) -o tty.o
	$(CC) -c tty/pty.c  $(KERNEL_INCLUDE) $(CFLAGS) -o pty.o


# link
	$(LD) -r -o ex_cdev.o  $(OBJS)
	cp ex_cdev.o  ../../
	rm *.o

clean:
	rm *.o    

