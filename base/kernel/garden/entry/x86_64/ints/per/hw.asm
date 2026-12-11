; Peripheral Hall (Pink)
; hw.asm
; This file handles the traps for the x86_64 processors.
; Only hw interrupts.
; Created by Fred Nora.

;
; Imports
;


;;
;; == Context =================
;;

; See:
; x64cont.c

; #bugbug
; ok, These global variables are used for saving the trap frame
; only by the BSP processor.

extern _contextSS        ; User Mode.
extern _contextRSP       ; User Mode.
extern _contextRFLAGS    ; User Mode.
extern _contextCS        ; User Mode.
extern _contextRIP       ; User Mode.

extern _contextDS
extern _contextES
extern _contextFS  ;?
extern _contextGS  ;?

extern _contextRAX
extern _contextRBX
extern _contextRCX
extern _contextRDX

extern _contextRSI
extern _contextRDI

extern _contextRBP

extern _contextR8
extern _contextR9
extern _contextR10
extern _contextR11
extern _contextR12
extern _contextR13
extern _contextR14
extern _contextR15

extern _contextCPL

; Array.
; Defined in x64cont.c
extern _context_fpu_buffer

; ...


align 16
__hw_fpu_buffer:
    times 512 db 0
align 16

;================================
global _DisableSSE
_DisableSSE:
    push rax
    mov rax, cr0
    or ax, 1 << 3    ;Set TS
    mov cr0, rax
    pop rax
    ret

;================================
global _EnableSSE
_EnableSSE:
    push rax
    mov rax, cr0
    and ax, ~(1 << 3)    ; Clear TS
    mov cr0, rax
    pop rax
    ret

;================================
; Advanced Vector Extensions is a SIMD (Single Instruction, Multiple Data) 
; instruction set introduced by Intel in 2011.
; AVX is enabled by setting bit 2 of the XCR0 register. 
; Bit 1 of XCR0 must also be set (indicating SSE support).
; See: 
; https://wiki.osdev.org/SSE
; https://en.wikipedia.org/wiki/AVX-512
global _x64_enable_avx
_x64_enable_avx:

    push rax
    push rcx
    push rdx

    xor rcx, rcx
    xgetbv     ; Load XCR0 register
    or eax, 7  ; Set AVX, SSE, X87 bits
    xsetbv     ; Save back to XCR0

    pop rdx
    pop rcx
    pop rax
    ret


; #todo: Move to unit 2
; ---------------------------------------------------------------------
; reboot -- Reboot the computer
hw_reboot:
	in al, 0x64
	test al, 00000010b		; Wait for an empty Input Buffer
	jne hw_reboot
	mov al, 0xFE
	out 0x64, al			; Send the reboot call to the keyboard controller
	jmp hw_reboot
; ----------------------------------------------------------------------



;--------------
; IRQ 5 - parallel port 2 and 3  or  sound card
;_irq5:
;    iretd

;--------------
; IRQ 6  floppy disk controller
;_irq6:
;    iretd


;=========================================================
; IRQ 9
;extern _xxxe1000handler
; Capture context
align 4  
global _irq9
_irq9:
; Maskable interrupt

    ;; #test
    jmp unhandled_irq
    jmp $

    ;cli
    ;pushad
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    
    ;push ds
    ;push es
    push fs
    push gs



    ;jmp _asm_reboot
    ;call _xxxe1000handler

    ;call _acpiHandler

    ;; EOI.
    ;; Order: Second, first.
    mov al, 0x20
    out 0xA0, al  
    IODELAY  
    out 0x20, al
    IODELAY  
    
    ;popad
    pop gs
    pop fs
    ;pop es
    ;pop ds
    
    ;#bugbug
    ;#todo: Pop the registers.
    ;popad
    
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ;sti
    iretq


;========================================================
; IRQ 10  The Interrupt is left open for the use 
; of peripherals (open interrupt/available, SCSI or NIC)
; nvidia
; Capture context
align 4  
global _irq10
_irq10:
; Maskable interrupt

    ;; #test
    jmp unhandled_irq
    jmp $

    ;cli
    ;pushad
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    
    ;push ds
    ;push es
    push fs
    push gs


    ;call _PciHandler1

    ;; EOI.
    ;; Order: Second, first.
    mov al, 0x20
    out 0xA0, al  
    IODELAY  
    out 0x20, al
    IODELAY  
    
    ;popad
    pop gs
    pop fs
    ;pop es
    ;pop ds
    
    ;#bugbug
    ;#todo: Pop the registers.
    ;popad
    
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ;sti
    iretq

;;==========================================


;=======================================
; IRQ 11 - The Interrupt is left open for 
; the use of peripherals (open interrupt/available, SCSI or NIC)
; audio.
; Capture context
align 4  
global _irq11
_irq11:
; Maskable interrupt

    ; int 3

    ;; #test
    jmp unhandled_irq
    jmp $

    ;cli
    ;pushad
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    
    ;push ds
    ;push es
    push fs
    push gs


    ;call _PciHandler2

    ;; EOI.
    ;; Order: Second, first.
    mov al, 0x20
    out 0xA0, al  
    IODELAY  
    out 0x20, al
    IODELAY  
    
    ;popad
    pop gs
    pop fs
    ;pop es
    ;pop ds
    
    ;#bugbug
    ;#todo: Pop the registers.
    ;popad
    
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ;sti
    iretq
;===================


;;============================================================	
; IRQ 13 
; CPU co-processor  or  integrated floating point unit  
; or  inter-processor interrupt (use depends on OS)
; Capture context
align 4  
global _irq13
_irq13:
; Maskable interrupt

    ;; #test
    jmp unhandled_irq
    jmp $

    ;cli

    ;push ax 
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    
    ;push ds
    ;push es
    push fs
    push gs

    ;call _coprocessorHandler

    ;; EOI.
    ;; Order: Second, first.
    mov al, 0x20
    out 0xA0, al  
    IODELAY  
    out 0x20, al
    IODELAY  
    
    ;pop ax
    pop gs
    pop fs
    ;pop es
    ;pop ds
    
    ;#bugbug
    ;#todo: Pop the registers.
    ;popad
    
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ;sti
    iretq

;==========================================



; Peripheral Hall (Pink)
; hw2.asm
; This file handles the traps for the x86_64 processors.
; Only hw interrupts.
; Created by Fred Nora.

;
; Imports
;


; ts
extern _task_switch_status

;----------------------------------------------
; _turn_task_switch_on:
;     + Cria um vetor para o timer, IRQ0.
;     + Habilita o funcionamento do mecanismo de taskswitch.
; Called by I_x64ExecuteInitialProcess in x64init.c
;
align 8

global _turn_task_switch_on
_turn_task_switch_on:

    cli 
    mov rax, qword PeripheralHall_irq0        ;definitivo
    mov rbx, qword 32
    ;call _setup_system_interrupt
    call _setup_system_interrupt_hw  ;#testing 0x8E00

    ;recarrega a nova idt (talvez seja necessario)
    ;lidt [IDT_register]

    ;status do mecanismo de taskswitch.
    mov qword [_task_switch_status], qword 1    ;UNLOCKED.
    ret


;-------------------------------------------------------------
; _turn_task_switch_off:
;     Desabilita a IRQ0 responsável por fazer o task switch.
;
global _turn_task_switch_off
_turn_task_switch_off:

    cli
    mov rax, qword unhandled_irq
    mov rbx, qword 32
    ;call _setup_system_interrupt
    call _setup_system_interrupt_hw  ;#testing 0x8E00

    ;status do mecanismo de taskswitch.
    mov qword [_task_switch_status], qword 0    ;LOCKED.
    ret

align 4


