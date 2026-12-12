; nicintel.asm



;;==========================================
; PeripheralHall_irqX_nic_handler:
; e1000 Intel nic handler.
; This is a work in progress!
; interrupção ?. irq ?;
; Temporary: interrupção 41. irq 9
; #bugbug: Remember, each nic can have a different interrupt 
; number, this handler was hardcoded just for irq9 in header3.asm 
; valid just for virtualbox. Maybe qemu uses another number.
; See _asm_nic_create_new_idt_entry() in ?.asm
; see: e1000.c

extern _irq_E1000
extern _nic_idt_entry_new_address

align 4  
global PeripheralHall_irqX_nic_handler
PeripheralHall_irqX_nic_handler:

    ;cli

; No caso do dispatcher lançar uma nova thread,
; então ele deve acionar enviar um EIO.

    ; mov dword [_irq0PendingEOI], 1

;; == Save context ====================
    
    ; #bugbug
    ; This is good only for the case where the interrupted thread was
    ; running in ring 3.

    ; Stack frame. (all double)
    pop qword [_contextRIP]     ; rip
    pop qword [_contextCS]      ; cs  (R3)
    pop qword [_contextRFLAGS]  ; rflags
    pop qword [_contextRSP]     ; rsp
    pop qword [_contextSS]      ; ss

    mov qword [_contextRDX], rdx 
    mov qword [_contextRCX], rcx 
    mov qword [_contextRBX], rbx 
    mov qword [_contextRAX], rax
     
    mov qword [_contextRBP], rbp
 
    mov qword [_contextRDI], rdi 
    mov qword [_contextRSI], rsi 

    mov qword [_contextR8], r8
    mov qword [_contextR9], r9
    mov qword [_contextR10], r10
    mov qword [_contextR11], r11
    mov qword [_contextR12], r12
    mov qword [_contextR13], r13
    mov qword [_contextR14], r14
    mov qword [_contextR15], r15

; Data segments
; gs,fs,es,ds
    xor rax, rax
    mov ax, gs
    mov word [_contextGS], ax
    mov ax, fs
    mov word [_contextFS], ax
    mov ax, es
    mov word [_contextES], ax
    mov ax, ds
    mov word [_contextDS], ax

; FPU
; See:
; https://wiki.osdev.org/SSE
    fxsave [_context_fpu_buffer]

; #todo
; Media, float pointers, debug.
; #important:
; We are using the kernel segment registers.
; Kernel data segments and stack.
; #bugbug: sempre a mesma pilha?
; Que pilha as interrupçoes de softwar estao usando?

;
; Calls
;

; cpl
; Get the first 2 bits of cs.
; see: x64cont.c
    mov rax, qword [_contextCS]  ;(R3)
    and rax, 3
    mov [_contextCPL], rax

; e1000 NIC device.
; See: e1000hw.c

    ; call _irq_E1000

; #test:
; Using the desired handler provided by the device driver in C.
; #ps: It's working.

    push r10
    mov r10, qword [_nic_idt_entry_new_address]
    call r10
    pop r10


; FPU
    fxrstor [_context_fpu_buffer]

; Release a bandit.

; 64bit
; This is a 64bit pointer to the pml4 table.

; #bugbug
; Não precisamos fazer refresh em todo tick,
; somente quando houver troca de tarefa.

    mov RAX, CR3  
    IODELAY 
    mov CR3, RAX  

; Wait TLB.
    ;IODELAY 
;
; == Restore context ====================
;

    ; Segments
    xor rax, rax
    mov ax, word [_contextDS]
    mov ds, ax
    mov ax, word [_contextES]
    mov es, ax
    mov ax, word [_contextFS]
    mov fs, ax
    mov ax, word [_contextGS]
    mov gs, ax

    mov r15, qword [_contextR15]
    mov r14, qword [_contextR14]
    mov r13, qword [_contextR13]
    mov r12, qword [_contextR12]
    mov r11, qword [_contextR11]
    mov r10, qword [_contextR10]
    mov r9,  qword [_contextR9]
    mov r8,  qword [_contextR8]

    mov rsi, qword [_contextRSI] 
    mov rdi, qword [_contextRDI] 
    
    mov rbp, qword [_contextRBP] 
    
    mov rax, qword [_contextRAX] 
    mov rbx, qword [_contextRBX] 
    mov rcx, qword [_contextRCX] 
    mov rdx, qword [_contextRDX] 

; Stack frame. (all double)
    push qword [_contextSS]      ; ss
    push qword [_contextRSP]     ; rsp
    push qword [_contextRFLAGS]  ; rflags
    push qword [_contextCS]      ; cs
    push qword [_contextRIP]     ; rip

; EOI: Order: Second, first.
    mov al, 0x20
    out 0xA0, al
    IODELAY
    IODELAY
    out 0x20, al
    ;IODELAY

    ;; variável usada pelo dispatcher.
    ;mov dword [_irq0PendingEOI], 0

    ; Acumulator.
    mov rax, qword [_contextRAX]

; #bugbug
; We do NOT need the 'sti'. 
; The flags in the 'eflags' will reenable it.

    ;sti
    iretq
;===========================





;;=================================================
;; # NIC #
;; O kernel chma isso provisoriamente para criar uma entrada
;; na idt para o nic Intel.
;; #bugbug: isso está em nicintel.c, 
;; mas precisa ser global para que todos possam usar.
;; talvez em kernel.h
;; isso funcionou, tentar configurar outras interupções com isso.

;; Isso foi declarado em nicintel.c
;;pegaremos o valor 41 e o endereço do handler.
extern _nic_idt_entry_new_number
extern _IDT_register

align 4
global _asm_nic_create_new_idt_entry
_asm_nic_create_new_idt_entry:

    push rax
    push rbx

    xor rax, rax
    xor rbx, rbx

;; Isso é o endereço da rotina de handler, em assembly;
;; está em hw.asm
;; #bugbug: não usaremos o endereço enviado pois temos que configurar 
;; o EOI e a pilha da rotina de handler.

    mov rax, qword PeripheralHall_irqX_nic_handler
    ;mov rax, qword [_nic_idt_entry_new_address]

; (41) ?
; Isso é o número da interrupção. 
; #bugbug: 
; Na virtualbox é 9 mas no qemu é 11?
; #todo
; We gotta get this number during the initialization
; and setup a valid number here not this hardcoded 41.

; ps:
; (32 +  9) on Virtualbox. (It's working)
; (32 + 11) on Qemu. (Still not working)

    mov rbx, qword [_nic_idt_entry_new_number]   ; OK, it works for Virtualbox
    ;mov rbx, qword 41  ;32+9                    ; OK, it works for Virtualbox

    call _setup_system_interrupt_hw  ; 0x8E00

;; #test: 
;; Não sei se precisa carregar novamente.
;; ok, sem problemas.
    lidt [_IDT_register] 
    pop rbx
    pop rax
    ret 
