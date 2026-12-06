# Makefile for building all commands

all:

# Compile libraries and toolkits for the commands in cmds/.
	make -C api/

# Compile base commands
	make -C cat/
	make -C cat00/
#	make -C echo/
#	make -C false/
#	make -C true/

# Compile extra commands
	make -C cmp/
#	make -C env/
#	make -C rect/
#	make -C replace/
#	make -C showfun/
#	make -C socket1/
#	make -C sum/

#	make -C tascii/

#	make -C tcrypt1/
#	make -C tcrypt2/
#	make -C template/
#	make -C tpass/

#	make -C tprintf/

#	make -C tty/
#	make -C udptest/
#	make -C unknown/

	make -C ed00/

#	make -C hexdump/

# Compile SDK commands
	make -C gramcnf/
	make -C js/
#	make -C miniyacc/
#	make -C n9/
#	make -C n10/
#	make -C n11/


	make -C reboot/
	make -C pubsh/
	make -C sh7/

	make -C shell/
	make -C shell2/
	make -C shell3/

	make -C sysinf/

	make -C shutdown/
	make -C uname/

#test:
	make -C http/
	make -C httpsrv/
	make -C tfile/


clean:
	-rm -f *.o 

clean-all:
	-rm -f *.o 
#	-rm -f api/libs/
#	-rm -f api/toolkits/
	-rm -f bin/*.BIN


