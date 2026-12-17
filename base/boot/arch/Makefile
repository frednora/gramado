# Build some stuff in boot/
# Created by Fred Nora.

NASM = nasm 

all:

# Create the virtual disk 0.
	@echo "Create VHD using nasm"
	@$(NASM) x86/bsp/vd/gramfat/main.asm \
	-I x86/bsp/vd/gramfat/ \
	-o GRAMHV.VHD 

# MBR (backup version)
# Create backup for MBR 0.
	@echo "Building MBRFAT16.BIN"
	@$(NASM) x86/bsp/vd/gramfat/bootcode/mbrfat16.asm \
	-I x86/bsp/vd/gramfat/ \
	-o MBRFAT16.BIN
	@echo "Copying MBRFAT16.BIN"
	@-cp MBRFAT16.BIN  x86/bin/

# MBR (backup version)
# Create backup for MBR 0.
	@echo "Building APX86.BIN"
	@$(NASM) x86/ap/ap_x86.asm -o APX86.BIN
# ...
	@echo "Copying APX86.BIN"
	@-cp APX86.BIN  x86/bin/


# --------
# BMGRAM.BIN
# ::Build BMGRAM.BIN. (Interface with dialog)
	@echo "Building BMGRAM.BIN"
	@$(MAKE) -C x86/bsp/bmgram/ 


# --------
# MIAMI.BIN
# ::Build MIAMI.BIN. (Interface with dialog)
	@echo "Building MIAMI.BIN"
	@$(MAKE) -C x86/bsp/miami/ 

# --------
# BLGRAM.BIN
# ::Build BLGRAM.BIN
# This is the bootloader for Gramado OS.
	@echo "Compiling BL.BIN"
	@$(MAKE) -C x86/bsp/blgram/ 

# #todo
# Maybe we can have another bootloader for a different 
# operating system kernel.

clean:
#todo
	-rm *.o 

clean-all:
	-rm *.o 
	-rm *.BIN 
#	-rm -rf arm/bsp/bin/*.BIN
	-rm -rf x86/bsp/bin/*.BIN
	-rm -rf MBRFAT16.BIN 
	-rm -rf GRAMHV.VHD 
 




