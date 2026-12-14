; irq0.asm - Timer
; Created by Fred Nora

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



;
; Callback support.
; See: callback.c, callback.h
;

; Flag
extern _f_callback_requested

; Flag for the state of callback restorer
extern _f_callback_restorer_done

; Context for the function
extern _ring3_callback_address
extern _ring3_callback_parm1
extern _ring3_callback_parm2
extern _ring3_callback_parm3
extern _ring3_callback_parm4





; #test
; Here we're gonna call the ring3handler for the 
; a target signal
;__doCallRing3Signalhandler:
; Get the RIP address.
    ;mov rbx, qword [_ring3_callback_address]
; Setup the stack frame.
    ;push qword [_contextSS]   ; ss
    ;push qword [_contextRSP]  ; rsp
    ;push qword 0x3000         ; rflags interrupçoes desabilitadas.
    ;push qword [_contextCS]   ; cs
    ;push rbx                  ; rip
; Go to the ring3 procedure.
    ;iretq

;------------------------------------------------
; Start a routine in ring3.
; + Essa rotina foi chamada somente quando o kernel estava usando
;   a paginação do aplicativo window server.
; + Interrupçoes desabilitadas
; + eoi não acionado.
; Nessa hora vamos para ring3 executar um código no aplicativo,
; uma interrupção gerada pelo aplicativo nos trará de volta
; par ao kernel na rotina callback_restorer, e por fim
; devemos definitivamente voltarmos para o aplicativo em ring 3,
; através da rotina irq0_release.
;
; IN:
; ss     - Reusado do contexto salvo do aplicativo.
; rsp    - Reusado do contexto salvo do aplicativo.
; rflags - ring3, interrupções desabilitadas.
; cs     - Reusado do contexto salvo do aplicativo.
; rbx    - rip
;

align 4
__doRing3Callback:

    ;int 3

; Restorer is not done
    mov qword [_f_callback_restorer_done], 0

    ; Valid only for ring 3.
    mov rax, qword [_contextCS]   ; Get CPL
    and rax, 3                    ; Select 2 bits
    ; Compare
    cmp rax, 3
    jne .R3Callbackfailed

; Build iretq frame: SS, RSP, RFLAGS, CS, RIP
    push qword [_contextSS]   ; ss
    push qword [_contextRSP]  ; rsp
    push qword 0x3000         ; rflags interrupçoes desabilitadas.
    push qword [_contextCS]   ; cs

; Get the RIP address
; Use the published address: 
; Read from the exported ring3_callback_address; 
; do not rely on CallbackEventInfo in assembly.
    mov rbx, qword [_ring3_callback_address]
    push rbx                  ; rip

; Clear the pivot flag before iretq: Enforce one-shot delivery.
    mov qword [_f_callback_requested], 0


; At this moment we already have the stack frame.
; let's setup the paramaters.
; Respecting the calling convention.

    mov rax, qword [_ring3_callback_parm1]
    ;mov rax, qword 1000 ; fake parameter
    mov rdi, rax 

    mov rax, qword [_ring3_callback_parm2]
    ;mov rax, qword 2000 ; fake parameter
    mov rsi, rax 

    mov rax, qword [_ring3_callback_parm3]
    ;mov rax, qword 3000 ; fake parameter
    mov rdx, rax 

    mov rax, qword [_ring3_callback_parm4]
    ;mov rax, qword 4000 ; fake parameter
    mov rcx, rax 

    ; Clear DF to avoid string op surprises
    cld

; Go to the ring3 procedure.
    iretq
; ------------------------------
.R3Callbackfailed:
    ; #todo Create a fancy routine for this failure.
    cli
    hlt
    jmp .R3Callbackfailed


;================================
; PeripheralHall_irq0:
;   IRQ0 - PIT timer interrupt (vector 32).
;   Captures CPU context (handling R0/R3 stack-frame differences),
;   calls the C-level timer handler, restores state, and releases.
;   EOI is expected in irq0_release (hw2.asm).
;================================

; Error codes: 
; PIT IRQ has no error code, but remember to handle exceptions 
; that push an error code (GP, PF, DF) with a variant entry stub.
;;=====================================================
;;  ## TIMER ##
;;=====================================================
;; PeripheralHall_irq0: 
;; IRQ 0. 
;; Timer interrupt handler
;; See:
;; pit.c
;; disp/ts.c
;;
;================================
extern _irq0_TIMER
; Capture context
align 4  
global PeripheralHall_irq0
PeripheralHall_irq0:
; Maskable interrupt

; #ps: Actually we dont need this in hw interrupts,
; because all the IDT entries are using 8E00, present, dpl=0, 
; interrupt gate, where the interrupts are disabled by default.

    cli

; Interrupções usam a pilha current no rsp quando o cpl = 0 e 
; usam a pilha do rsp0 quando cpl = 3

; #ps:
; When CPL=0 we use the regular kernel stack.
; When CPL=3 we use the rsp0 from TSS.
; Ring 0 threads don't need rsp0 in TSS.

; No caso do dispatcher lançar uma nova thread,
; então ele deve acionar enviar um EIO.
    ; mov dword [_irq0PendingEOI], 1

;; == Save context ====================
    
    ; Stack frame. (all double)
    pop qword [_contextRIP]     ; rip
    pop qword [_contextCS]      ; cs  (R3)
    pop qword [_contextRFLAGS]  ; rflags

;.TestCPL:

    ;push rax
    ;mov rax, qword [_contextCS]  ; Get CPL
    ;and rax, 3                   ; Select 2 bits

    ; This is a ring 0 thread
    ;cmp rax, 0
    ;je .R0Thread

    ; This is a ring 3 thread
    ;cmp rax, 3
    ;je .R3Thread 

; Fail: Fatal error
; .InvalidCPL:
    ;pop rax
    ;jmp .InvalidThread

; ------------------------------------------------
; Stackframe for ring 0 has only 3 elements
;.R0Thread:
    ;mov qword [_contextRSP], rsp   ; save current kernel stack pointer
    ;xor rax, rax 
    ;mov ax, ss
    ;mov qword [_contextSS], rax     ; save kernel stack segment
    ;pop rax
    ;jmp .AfterStackFrame

; ------------------------------------------------
; Stack frame for ring 3 has 5 elements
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
; Capture the context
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
; FS/GS bases come from MSRs (IA32_FS_BASE, IA32_GS_BASE), 
; not the selector’s descriptor base. 
; Moving a selector into fs/gs does not set their base; 
; you need wrmsr if you use per-CPU or TLS bases. 
; Saving/restoring just the selectors may not preserve 
; what you expect.
    mov ax, gs
    mov word [_contextGS], ax
    mov ax, fs
    mov word [_contextFS], ax
; DS and ES are largely ignored for data addressing in long mode.
; Loading them is typically redundant.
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
    mov rax, qword [_contextCS]
    and rax, 3
    mov [_contextCPL], rax

; Timer and taskswitching
; See: pit.c
; #ps: This service was implemented in pit.c, 
; but it doesn't need to be this way. Because the interrupt that 
; calls this interrupt handler can be other than pit, 
; it can be local apic timer or hpet for example.

    push r10
    mov r10, qword _irq0_TIMER
    call r10
    pop r10

; Check the return value.
; 0x80 is the flag that tells us to skip the cr3 reload.
; bit 7: Skip CR3 reload (same thread continues)

    and rax, 0x80     ; isolate the skip bit
    cmp rax, 0x80
    je .SkipCR3Reload

    mov rax, cr3
    IODELAY
    mov cr3, rax

.SkipCR3Reload:

; FPU
    fxrstor [_context_fpu_buffer]

; Release a bandit.
; see: hw2.asm
    jmp irq0_release

; --------------------------------------
.InvalidThread:
    cli
    hlt
    jmp .InvalidThread
; --------------------------------------

; -------------------------------------
; irq0_release:
;   Common release path for IRQ0 (PIT timer).
;   Optionally performs a ring3 callback handoff,
;   refreshes CR3 (if necessary), restores CPU context,
;   sends EOI, and returns via iretq.
; See: _irq0 in hw1.asm, ts.c, pit.c, sci.c.
; -------------------------------------


; -------------------------------------
; Irq0 release.
; Timer interrupt.
; See: _irq0 in hw1.asm.
; See: ts.c, pit.c, sci.c.
align 4  
irq0_release:

; ring3 callback
; Se a flag indicar que sim,
; então iremos efetuar um iretq para dentro
; do processo window server.
; Quem aciona essa flag é tsThreadSwitch() em ts.c.
; Depois que o contexto esta salve e se certificou
; que estamos rodando a thread de controle do window server.
; #importante: Antes da troca de tarefa, 
; então cr3 permanece sendo o do processo window server.
; #bugbug: 
; Precisa realmente ser antes de ts.c trocar de tarefa e 
; o contexto precisa estar salvo.
; Se fosse depois, então saltaríamos para outra tarefa
; diferente do window server e usaríamos endereços errados.
    mov rax, qword [_f_callback_requested]
    and  rax, 0xFFFF
; Callback ring3 procedure
    cmp rax, 0x1234
    je __doRing3Callback

; 64bit
; This is a 64bit pointer to the pml4 table.

; #bugbug
; CR3 refresh: 
; We flush TLB each tick; only do it when switching address spaces. 
; Otherwise it’s needless overhead.

    ;mov RAX, CR3  
    ;IODELAY 
    ;mov CR3, RAX  

; Wait TLB

    ;IODELAY 

;
; == Restore context ====================
;

    ; Segments
    xor rax, rax
; DS and ES are largely ignored for data addressing in long mode; 
; loading them is typically redundant.
    mov ax, word [_contextDS]
    mov ds, ax
    mov ax, word [_contextES]
    mov es, ax
; FS/GS bases come from MSRs (IA32_FS_BASE, IA32_GS_BASE), 
; not the selector’s descriptor base. 
; Moving a selector into fs/gs does not set their base; 
; you need wrmsr if you use per-CPU or TLS bases. 
; Saving/restoring just the selectors may not preserve 
; what you expect.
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

    ; #bugbug: We need a panic here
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

; EOI for timer - Only the first PIC

    mov al, 20h
    out 20h, al  

    ;; variável usada pelo dispatcher.
    ;mov dword [_irq0PendingEOI], 0

; Acumulator
    mov rax, qword [_contextRAX]

; #bugbug
; We do NOT need the 'sti'.
; The flags in the 'rflags' will reenable it.
; IRETQ will re‑enable them safely.

    ; #test: We are testing it with nout the sti.
    ; Avoiding extra timer interrupt.
    ;sti

    iretq

; --------------------------------------
; #todo: Call a fancy worker instead
.InvalidThread:
    cli
    hlt
    jmp .InvalidThread
; --------------------------------------
.debugBreakpoint:
    int 3

align 4

