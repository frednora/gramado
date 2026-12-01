; transfer.inc
; Transfer the execution to the 64bit kernel image.
; 2023 - Created by Fred Nora

; ==========================================================================
; OVERVIEW
; ==========================================================================
; This is the last step of the 32-bit boot loader.
; It is called by SetUpPaging() in pages.c.
;
; STATE ON ENTRY (prepared by pages.c)
;   - 32-bit protected mode, paging still OFF.
;   - CR4.PAE = 1.
;   - CR3     = physical address of boot_pml4 (0x00900000).
;   - EFER.LME = 1 (long mode enabled, but not active yet).
;
; WHAT THIS ROUTINE DOES
;   1. Reloads CR3.
;   2. Sets CR0.PG. With PAE and EFER.LME already set, this ACTIVATES
;      long mode (EFER.LMA becomes 1). The CPU is now in long mode but in
;      COMPATIBILITY mode, because CS still holds the old 32-bit descriptor.
;   3. Loads the 64-bit GDT.
;   4. Reloads DS and ES with the 64-bit data selector.
;   5. Loads the boot parameters into registers.
;   6. Far jump to GDT64.Code:KERNEL_ENTRY_POINT_VA. Loading a CS with
;      L=1 and D=0 is what finally enters real 64-bit mode.
;
; OPERATING MODES (decided by EFER.LMA and the CS descriptor)
;
;     Mode                          EFER.LMA   CS.L   CS.D
;     ----------------------------  --------   ----   ----
;     Legacy protected mode (32)    0          0      1
;     Long mode, compatibility 32   1          0      1
;     Long mode, compatibility 16   1          0      0
;     Long mode, 64-bit mode        1          1      0
;
;   Between step 2 and step 6 the CPU runs in "compatibility 32".
;
; MEMORY REQUIREMENTS
;   Paging is switched on in the middle of this routine, so the next
;   instruction fetch already goes through the page tables. The following
;   must be reachable through the identity map of the first 2 MB
;   (PD entry 0 in pages.c):
;     - this code, its stack and the GDT64 table;
;     - the bootblock at 0x00090000.
;   The kernel entry point is reached through PD entry 384:
;     virtual 0x30001000 -> physical 0x00101000.
;
;   #test: New address considering the entry 511 in pml4
;     virtual 0xFFFFFF8030001000 -> physical 0x00101000.
;
; REGISTERS PASSED TO THE 64-BIT KERNEL ENTRY
;     EAX = 0
;     EBX = 0x00090000  address of the bootblock
;     ECX = 0
;     EDX = 1234        bootblock signature
;
; #todo (interrupts)
;   This routine does not execute CLI. Interrupts must be disabled before
;   CR0.PG is set. In pages.c the CLI is commented out, so check that head.s
;   already disabled them. A 32-bit IDT is not valid once long mode is
;   active, so an interrupt here would end in a triple fault.
; #todo (stack segment)
;   SS is not reloaded here. The 64-bit kernel must set up its own stack and
;   segment registers as soon as it starts.
; #todo (GDT pointer)
;   lgdt runs in 32-bit mode, so it reads a 6-byte pointer (16-bit limit and
;   32-bit base). Check that GDT64.Pointer is laid out that way and that the
;   GDT64 table is below 2 MB.
; #todo (entry point)
;   KERNEL_ENTRY_POINT_VA must match KERNELIMAGE_ENTRYPOINT_VA in x64gva.h
;   and the kernel linker script.
; ==========================================================================

;
; Bootblock
;

; Physical address of the boot block that the loader filled before.
BOOTBLOCK_ADDRESS EQU  0x00090000
; Magic value (1234 decimal = 0x4D2) that the kernel can use to check
; that the bootblock is valid.
BOOTBLOCK_SIGNATURE EQU  1234

;
; Kernel image
;

;KERNEL_BASE_VA       EQU  0x30000000
; Virtual address of the 64-bit kernel entry point:
; KERNEL_BASE_VA + 0x1000. The kernel image is loaded at physical 0x00100000.

KERNEL_ENTRY_POINT_VA EQU  0x30001000

; #test: 
; New address considering the entry 511 in pml4
; KERNEL_ENTRY_POINT_VA EQU  0xFFFFFF8030001000


; ================================
; Transfer to the 64bit kernel.
; The C part jumps here after the initialization,
; so we can finally jump to the kernel.
; Called by SetUpPaging() in pages.c.

global _BlTransferTo64bitKernel
_BlTransferTo64bitKernel:

; cr3
; Flush
; Reload CR3 with its own value. It still points to boot_pml4.
; Paging is still off, so this is harmless.

    mov EAX, CR3  
    ; nop
    mov CR3, EAX

; cr0
; Enable paging to activate long mode
; Enable paging and protected mode.
; The paging was NOT enabled in pages.c
; Bit 31 (PG) turns paging on; bit 0 (PE) is already set and stays set.
; After this instruction the CPU is in compatibility mode.

    mov ebx, cr0
    or ebx, 0x80000001 
    mov cr0, ebx 

; GDT
; Load the 64-bit global descriptor table.

    lgdt [GDT64.Pointer]

; We are still in compatibility mode here (CS has not been changed yet),
; so this is the moment to set up DS and ES.
; #todo: Review this.
; The operating mode is determined by CS.L and CS.D:
;   64-bit mode:               CS.L = 1 and CS.D = 0
;   32-bit compatibility mode: CS.L = 0 and CS.D = 1
;   16-bit compatibility mode: CS.L = 0 and CS.D = 0
; In 64-bit mode the base and limit of DS and ES are ignored, but loading a
; valid data selector avoids leaving stale values in them.

    xor eax, eax
    mov ax, GDT64.Data  ;0x10
    mov ds, ax
    mov es, ax
    ;mov fs, ax
    ;mov gs, ax

;
; Go!
;

; IN:
; We have a bootblock at 0x00090000.
; We filled the bootblock during the bl initialization,
; see the file head.s in this project.
; #todo: 
; We need to pass the 'Gramado mode',
; many things in the system depend on it.
; This works on real hardware.
; Jump to the 64bit code in KERNEL.BIN.
; It will change the game and we will enter in 64bit long mode.
; See: _kernel_entry_point in head_64.asm.
; search for '__HEAD'.

; Parameters
; EAX = 0, EBX = bootblock address, ECX = 0, EDX = bootblock signature.
; Only the low 32 bits are set here because we are in compatibility mode,
; so the 64-bit entry code should read EBX and EDX.

    xor eax, eax
    mov ebx, dword BOOTBLOCK_ADDRESS
    xor ecx, ecx 
    mov edx, dword BOOTBLOCK_SIGNATURE

; Transfer the execution to the 64bit kernel image
; Far jump: loads CS with the 64-bit code selector (CS.L = 1, CS.D = 0)
; and jumps to virtual 0x30001000. From this instruction on we run in
; real 64-bit mode.

    jmp GDT64.Code:KERNEL_ENTRY_POINT_VA

; Hang
; Not reached: the far jump above does not return.
bl_Loop2:
    cli
    hlt
    jmp bl_Loop2

