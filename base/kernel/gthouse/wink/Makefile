# wink/
# Compile all the files and create p2_wink.o

# Makefile for the user interaction support.
# Keyboard, mouse and display.

INCLUDE = ../../include

AS	= as
LD	= ld
CC	= gcc
AR	= ar
MAKE	= make
NASM	= nasm
OBJCOPY	= objcopy
OBJDUMP	= objdump
#LEX	= flex
#YACC	= bison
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

# Everything is a file.
OBJS = dispsrv.o \
surface.o pixel.o line.o rect.o bitblt.o bg.o font.o char.o text.o \
gre.o window.o gdi.o \
obroker.o output.o ibroker.o input.o shell.o \
osshell.o user.o \
wink.o    


all:

# The display server support
	$(CC) -c gdi/dispsrv.c     $(KERNEL_INCLUDE) $(CFLAGS) -o dispsrv.o
# gdi/gre - Graphics Engine interface.
	$(CC) -c gdi/gre/surface.c  $(KERNEL_INCLUDE) $(CFLAGS) -o surface.o
	$(CC) -c gdi/gre/pixel.c   $(KERNEL_INCLUDE) $(CFLAGS) -o pixel.o
	$(CC) -c gdi/gre/line.c    $(KERNEL_INCLUDE) $(CFLAGS) -o line.o
	$(CC) -c gdi/gre/rect.c    $(KERNEL_INCLUDE) $(CFLAGS) -o rect.o
	$(CC) -c gdi/gre/bitblt.c  $(KERNEL_INCLUDE) $(CFLAGS) -o bitblt.o
	$(CC) -c gdi/gre/bg.c      $(KERNEL_INCLUDE) $(CFLAGS) -o bg.o
	$(CC) -c gdi/gre/font.c    $(KERNEL_INCLUDE) $(CFLAGS) -o font.o
	$(CC) -c gdi/gre/char.c    $(KERNEL_INCLUDE) $(CFLAGS) -o char.o
	$(CC) -c gdi/gre/text.c    $(KERNEL_INCLUDE) $(CFLAGS) -o text.o
	$(CC) -c gdi/gre/gre.c     $(KERNEL_INCLUDE) $(CFLAGS) -o gre.o
# gdi - Interface
	$(CC) -c gdi/gdi.c     $(KERNEL_INCLUDE) $(CFLAGS) -o gdi.o


# window
	$(CC) -c user/window.c  $(KERNEL_INCLUDE) $(CFLAGS) -o window.o
# osshell support
	$(CC) -c user/osshell.c  $(KERNEL_INCLUDE) $(CFLAGS) -o osshell.o

# evi - Event interface
	$(CC) -c user/evi/obroker.c  $(KERNEL_INCLUDE) $(CFLAGS) -o obroker.o
	$(CC) -c user/evi/output.c   $(KERNEL_INCLUDE) $(CFLAGS) -o output.o
	$(CC) -c user/evi/ibroker.c  $(KERNEL_INCLUDE) $(CFLAGS) -o ibroker.o
	$(CC) -c user/evi/input.c    $(KERNEL_INCLUDE) $(CFLAGS) -o input.o

# emergeny shell
	$(CC) -c user/shell.c    $(KERNEL_INCLUDE) $(CFLAGS) -o shell.o

# user - User interaction interface.
	$(CC) -c user/user.c      $(KERNEL_INCLUDE) $(CFLAGS) -o user.o

# Wrapper for all the interfaces in this module
	$(CC) -c wink.c  $(KERNEL_INCLUDE) $(CFLAGS) -o wink.o


# link
	$(LD) -r -o ex_wink.o  $(OBJS)
	cp ex_wink.o ../../
	rm *.o

clean:
	rm *.o

