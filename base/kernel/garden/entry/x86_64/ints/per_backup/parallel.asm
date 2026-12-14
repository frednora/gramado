; parallel.asm

;===================================================
;IRQ 7 parallel port 1. 
; It is used for printers 
; or for any parallel port 
; if a printer is not present. It can also be potentially 
; be shared with a secondary sound card with careful 
; management of the port.
;; The correct way to handle an IRQ 7 is to first check the master PIC 
;; chip's ISR to see if the IRQ is a spurious IRQ or a real IRQ. 
;; If it is a real IRQ then it is treated the same as any other real 
;; IRQ. If it is a spurious IRQ then you ignore it 
;; (and do not send the EOI). 
; Capture context
align 4  
global _irq7
_irq7:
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

; ++
; ================================================
; #test
; Testing the spurious interrupt management.

    xor rax, rax
    mov  al, 03h                ; PIC.OCW3 set function to read ISR (In Service Register)
    out  23h, al                ; write to PIC.OCW3 master
    in   al, 20h                ; read ISR master.
    test al, 80h                ; if the in-service register does not have IR7 bit set
    jz short ExitParallelPort_WithoutEOI   ; this would be a spurious interrupt.

; ================================================
; --

;; Not spurious
;; So this is a norma parallel por interrupt.

    ;call _first_parallel_port_Handler

; EOI. Master. for parallel port
ExitParallelPort_WithEOI:

    ;xor rax, rax
    mov al, 0x20
    out 0x20, al   
    ;IODELAY  

; No eoi for irq 7 spurious
ExitParallelPort_WithoutEOI:
  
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

