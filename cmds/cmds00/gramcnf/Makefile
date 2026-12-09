# gramcnf:
# Language Interpreter for Gramado OS.
# It's a small virtual-machine-based language runtime.
# At the moment it looks like a declarative metadata language 
# with script capabilities.
# Configuration Language + Metadata Language + Scripting Language
# 2019 - Created by Fred Nora.


#VERSION = 0
#PATCHLEVEL = 0
#SUBLEVEL = 0
#EXTRAVERSION =
#NAME = gramcnf

# usermode cross compiler flags.
CFLAGS = -Wall
CFLAGS += -Wundef
CFLAGS += -Wmissing-prototypes
CFLAGS += -Wno-uninitialized
CFLAGS += -Wno-format-security
CFLAGS += -Wno-trigraphs
CFLAGS += -Werror=strict-prototypes
CFLAGS += -Werror=implicit-function-declaration
CFLAGS += -Werror=return-type
CFLAGS += -std=gnu89
CFLAGS += -m64
CFLAGS += -s
CFLAGS += -static
CFLAGS += -fcommon
CFLAGS += -fgnu89-inline
CFLAGS += -finline-functions
CFLAGS += -fshort-wchar
CFLAGS += -ffreestanding
CFLAGS += -fleading-underscore
CFLAGS += -fstrict-overflow
CFLAGS += -nostdlib
CFLAGS += -nodefaultlibs
CFLAGS += -nostdinc
CFLAGS += -fno-builtin
CFLAGS += -fno-stack-protector
CFLAGS += -fno-strict-aliasing
CFLAGS += -fno-PIE
CFLAGS += -fno-pie
CFLAGS += -fno-omit-frame-pointer
CFLAGS += -fno-optimize-sibling-calls    
#CFLAGS += -O3

LIBC    = ../api/libs/rtl/include/
LIBCOBJ = ../api/libs/rtl/obj

# Objects
myObjects = crt0.o rtl.o \
ctype.o stdlib.o stdio.o string.o strtol.o unistd.o termios.o ioctl.o fcntl.o \
globals.o emit.o lexer.o parser.o vm.o tree.o run.o \
main.o    


.PHONY: all all-c gramcnf-link finalize clean

all: main.o all-c gramcnf-link finalize clean
	@echo "Ok?"

main.o:
	gcc  -c  main.c  -I $(LIBC) $(CFLAGS)  -o  main.o

all-c:


	gcc -c emit.c -I $(LIBC) $(CFLAGS) -o emit.o

# core/

	gcc -c core/lexer.c   -I $(LIBC) $(CFLAGS) -o lexer.o
	gcc -c core/parser.c  -I $(LIBC) $(CFLAGS) -o parser.o
	gcc -c core/vm.c      -I $(LIBC) $(CFLAGS) -o vm.o

	gcc -c globals.c  -I $(LIBC) $(CFLAGS) -o globals.o
	gcc -c tree.c     -I $(LIBC) $(CFLAGS) -o tree.o
	gcc -c run.c      -I $(LIBC) $(CFLAGS) -o run.o

# rtl
	cp $(LIBCOBJ)/crt0.o    .
	cp $(LIBCOBJ)/rtl.o    .
	cp $(LIBCOBJ)/ctype.o   .
	cp $(LIBCOBJ)/stdio.o   .
	cp $(LIBCOBJ)/stdlib.o  .
	cp $(LIBCOBJ)/string.o  .
	cp $(LIBCOBJ)/strtol.o  .
	cp $(LIBCOBJ)/time.o    .
	cp $(LIBCOBJ)/unistd.o  .
	cp $(LIBCOBJ)/termios.o .
	cp $(LIBCOBJ)/ioctl.o   .
	cp $(LIBCOBJ)/fcntl.o   .

# Generate the executable file
gramcnf-link:
	ld -m elf_x86_64 -T ../link.ld -o GRAMCNF.BIN $(myObjects)    

finalize:
	cp GRAMCNF.BIN  ../bin
clean:
	-rm *.o
	-rm GRAMCNF.BIN 
