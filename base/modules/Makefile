# Compile all the loadable kernel modules.
# For now these are not dynlinked modules.
# Created by Fred Nora.


KMODULE_00 := barn
RING3_STUFF := services

all:
	make -C $(KMODULE_00)/
	make -C $(RING3_STUFF)/

clean:
	-rm bin/*.BIN

clean-all:

	-rm bin/*.BIN

	-rm $(KMODULE_00)/*.o
	-rm $(RING3_STUFF)/*.o

	-rm $(KMODULE_00)/*.BIN 
	-rm $(RING3_STUFF)/bin/*.BIN

