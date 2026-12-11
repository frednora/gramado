; rtc.asm


;================================================
; PeripheralHall_irq8:
;     System CMOS, Realtime clock.
;     IRQ 8 - real-time clock (RTC)
;
; Capture context
align 4  
global PeripheralHall_irq8
PeripheralHall_irq8:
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

    ;call _irq8_RTC

; EOI
; Order: Second, first.
    mov al, 0x20
    out 0xA0, al  
    IODELAY  
    IODELAY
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
;;============================

