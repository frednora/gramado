

;============================================
; PeripheralHall_irq14:
;     Tratador de interrupções para unidade master.
;     IRQ 14 - primary ATA channel 
;     ( ATA interface usually serves hard disk drives and CD drives ) 
;     O timer precisa ser desbilitado. ??
extern _irq14_PRIMARY_IDE
; Capture context
align 4  
global PeripheralHall_irq14
PeripheralHall_irq14:
; Maskable interrupt

    ; #todo
    ; Work on this routine to make it kinda like the irq0.
    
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
    call _irq14_PRIMARY_IDE

    fxrstor [__hw_fpu_buffer]

; EOI
; Order: Second, first.
    MOV AL,020h
    OUT 0A0h,AL
    IODELAY
    IODELAY  
    OUT 020h,AL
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

    iretq 

