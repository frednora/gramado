# Garden

#
# Config
#

include config.mk

ifeq ($(CONFIG_USE_VERBOSE),1)
# Not silent. It prints the commands.
	Q =
else
# silent
	Q = @
endif


all:

	@echo "garden: all"

# Entries: 
#  + Boot time entry
#  + AP initialization entry
#  + Interrupt time entry

	$(Q)make -C entry/

# Init: 
# BSP main routine
# APs main routine

	$(Q)make -C init/

	$(Q)make -C sysinit/

clean:
	-rm entry/*.o
	-rm init/*.o
	-rm sysinit/*.o

clean-all:
	-rm entry/*.o
	-rm init/*.o
	-rm sysinit/*.o

