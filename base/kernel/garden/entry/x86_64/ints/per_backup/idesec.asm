
;=================================================	
; PeripheralHall_irq15:
;     Tratador de interrupções para unidade slave.
;     IRQ 15 - secondary ATA channel
;     O timer precisa ser desbilitado. ??
;; The correct way to handle an IRQ 15 is similar, but a little trickier 
;; due to the interaction between the slave PIC and the master PIC. 
;; First check the slave PIC chip's ISR to see if the IRQ is a spurious 
;; IRQ or a real IRQ. If it is a real IRQ then it is treated the same 
;; as any other real IRQ. If it's a spurious IRQ then don't send the 
;; EOI to the slave PIC; however you will still need to send the EOI 
;; to the master PIC because the master PIC itself won't know that it 
;; was a spurious IRQ from the slave. 
extern _irq15_SECONDARY_IDE
; Capture context
align 4  
global PeripheralHall_irq15
PeripheralHall_irq15:
; Maskable interrupt

    ; #todo
    ; Work on this routine to make it kinda like the irq0.

    ;cli
    
    ;push eax
    ;PUSHAD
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
    pushfq

    fxsave [__hw_fpu_buffer]

; See: atairq.c
    call _irq15_SECONDARY_IDE

    fxrstor [__hw_fpu_buffer]

; #bugbug
; #todo
; Spurious int for irq15.
; It's different from irq7

; EOI
; Order: Second, first.
    MOV AL, 020h
    OUT 0A0h, AL
    IODELAY
    IODELAY  
    OUT 020h, AL
    ;IODELAY
    ;IODELAY  

    ;POPAD
    ;pop eax
    popfq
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
; =======================


