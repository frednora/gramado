
; see: serial.c
; Shared with all the ports for now
extern _DUMMY_SERIAL_HANDLER


;====================================================
; IRQ 4 - serial port controller for serial port 1 
;(shared with serial port 3, if present)
; See: serial.c
;extern _serial1_handler
;extern _serial3_handler
; Capture context
align 4  
global _irq4
_irq4:
; Maskable interrupt

    ; #todo
    ; Work on this routine to make it kinda like the irq0.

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

    ;call _serial1_handler
    ;call _serial3_handler
    ; Using this for now because we need the EOI in MP mode.
    call _DUMMY_SERIAL_HANDLER

; EOI - Only the first PIC.
    mov al, 0x20
    out 0x20, al
    ;IODELAY  
    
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
;================================


