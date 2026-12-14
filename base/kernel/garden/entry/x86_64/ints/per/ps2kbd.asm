; ps2kbd.asm
; Created by fred Nora

;;
;; == Context =============================================
;;

; See:
; x64cont.c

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

; ...



;========================================
; PeripheralHall_irq1:
;     IRQ 1 - Keyboard.
; See:
; keyboard.c
;
extern _xxxxIRQ1_DEBUG_MESSAGE
extern _irq1_KEYBOARD
; Capture context
align 4  
global PeripheralHall_irq1  
PeripheralHall_irq1:
; Maskable interrupt

    ; #bugbug
    ; #todo:
    ; We also need to be careful if the interrupted thread 
    ; is a ring 0 thread or a ring 3 thread, because the stack frame is different.

    cli

; No caso do dispatcher lançar uma nova thread,
; então ele deve acionar enviar um EIO.

    ; mov dword [_irq1PendingEOI], 1

;; == Save context ====================   

; Pop only the common part of the stack frame, 
; which is the same for both ring 0 and ring 3 threads.

    pop qword [_contextRIP]     ; rip
    pop qword [_contextCS]      ; cs (R3)
    pop qword [_contextRFLAGS]  ; rflags

;.TestCPL:

    ;push rax
    ;mov rax, qword [_contextCS]  ; Get CPL
    ;and rax, 3                   ; Select 2 bits

    ;cmp rax, 0
    ;je .R0Thread
    ;cmp rax, 3
    ;je .R3Thread 
    ;pop rax
    ;jmp .InvalidThread

; ------------------------------------------------
; Stackframe for ring 0 has only 3 elements.
;.R0Thread:
    ; int 3 ;#debug: A ring 0 thread was interrupted by the keyboard interrupt. 
    ;mov qword [_contextRSP], rsp   ; save current kernel stack pointer
    ;xor rax, rax 
    ;mov ax, ss
    ;mov qword [_contextSS], rax     ; save kernel stack segment
    ;pop rax
    ;jmp .AfterStackFrame

; ------------------------------------------------
; Stack frame for ring 3 has 5 elements.
;.R3Thread:
    ;pop rax
    pop qword [_contextRSP]     ; rsp
    pop qword [_contextSS]      ; ss

    ; #todo:
    ; This is because we need to know the
    ; information about the current core.
    ; gs is the segment and the base address contain structured data.
    ; swapgs

    ;jmp .AfterStackFrame

; ------------------------------------------------
;.AfterStackFrame:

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
    mov qword [_contextCPL], rax

; See: keyboard.c
    push r10
    mov r10, qword _irq1_KEYBOARD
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


; --------------------------------------------
; Stack frame saga

    ;----------------------------------------
    ; Now rebuild the hardware-saved stack frame.
    ; The appropriate frame is chosen based on _contextCPL.
    ;----------------------------------------

    ;mov rax, qword [_contextCS]   ; Get CPL
    ;and rax, 3                    ; Select 2 bits

    ; Compare
    ;cmp rax, 0
    ;je .restore_kernel_mode    ; It is a ring 0 thread
    ;cmp rax, 3
    ;je .restore_user_mode      ; It is a ring 3 thread

    ; #bugbug
    ; We need a panic here.
    ;jmp .InvalidThread

; ------------------------------------------------
; Stack frame. (all double)
; Stackframe for ring 0 has only 3 elements.
;.restore_kernel_mode:
    ; Stack frame for ring 0 with 3 elements, 
    ; because the last thread was ring 0.
    ;push qword [_contextRFLAGS]  ; rflags
    ;push qword [_contextCS]      ; cs
    ;push qword [_contextRIP]     ; rip
    ;jmp .stackframe_done

; ------------------------------------------------
; Stack frame. (all double)
; Stack frame for ring 3 has 5 elements.
;.restore_user_mode:
    ; Stack frame for ring 3 has 5 elements.
    push qword [_contextSS]      ; ss
    push qword [_contextRSP]     ; rsp
    push qword [_contextRFLAGS]  ; rflags
    push qword [_contextCS]      ; cs
    push qword [_contextRIP]     ; rip

    ; Restore gs for usermode threads
    ; swapgs

; ------------------------------------------------
;.stackframe_done:

    ; send EOI to XT keyboard
    ;in      al, 061h
    ;mov     ah, al
    ;or      al, 080h
    ;out     061h, al
    ;mov     al, ah
    ;out     061h, al

; EOI - Only the first PIC.
; #remember: In the case os SMP. It was already done in C.

    xor rax, rax 
    MOV AL, 020h
    OUT 020h, AL
    ;IODELAY  

    ;; variável usada pelo dispatcher.
    ;mov dword [_irq1PendingEOI], 0

    ; Acumulator
    mov rax, qword [_contextRAX]

; #bugbug
; We do NOT need the 'sti'. 
; The flags in the 'eflags' will reenable it.

    ;sti
    iretq
;;===========================

.InvalidThread:
    cli
    hlt
    jmp .InvalidThread

