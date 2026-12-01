# Compile all the loadable kernel modules.
# For now these are not dynlinked modules.
# Created by Fred Nora.


KMODULE_00 := barn

all:
	make -C $(KMODULE_00)/
	make -C servers/


clean:
	-rm bin/*.BIN

clean-all:

	-rm $(KMODULE_00)/*.o
	-rm servers/*.o


	-rm bin/*.BIN
	-rm $(KMODULE_00)/*.BIN 
	-rm servers/bin/*.BIN


