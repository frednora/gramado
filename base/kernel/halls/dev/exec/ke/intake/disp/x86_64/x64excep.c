// x64fault.c
// Handling Exceptions: (Faults, Traps and Aborts) for x86_64
//
// ps: 
// This belongs to the dispatcher module. Beucase when a 
// exception occurs we need to dispatch to the appropriate handler.
// Sometimes this handler can be in the kernel and 
// sometimes it can be in the user space.
// When the handler is in the user mode, we need to use 
// a registered callback/signal function in the user space.
//
// Created by Fred Nora.

#include <kernel.h>

struct exception_info_d ExceptionInfo;


/*
Intel Exceptions Overview

The IDT (Interrupt Descriptor Table) has 256 entries.
The first 32 vectors (0–31) are reserved for CPU exceptions.

Exceptions are classified as:
 + Faults: Correctable conditions (e.g., page fault).
 + Traps: Reported immediately after the instruction.
 + Aborts: Severe, unrecoverable errors
*/

/*
Floating-Point Related Exceptions

Vector 0: 
#DE – Divide Error
Raised when integer or floating-point division by zero occurs.

Vector 7: 
#NM – Device Not Available
Raised when floating-point or SIMD instructions are executed but the FPU/SIMD unit is disabled.

Vector 16: 
#MF – x87 Floating-Point Error
Raised when the x87 FPU detects an error 
(e.g., divide-by-zero, invalid operation, overflow, underflow, precision loss, denormal operand).

Vector 19: 
#XM – SIMD Floating-Point Exception
Raised for SSE/SSE2/SIMD instructions when floating-point errors occur 
(similar conditions as x87 but for vectorized ops).
*/

/*
Types of Floating-Point Errors

The floating-point unit (FPU) and SIMD units can signal:
 + Invalid Operation: e.g., sqrt of a negative number.
 + Divide-by-Zero: denominator = 0.
 + Overflow: result too large to represent.
 + Underflow: result too small (close to zero).
 + Precision Loss (Inexact Result): rounding errors.
 + Denormal Operand: operand too small, treated as denormalized.
*/

// --------------------------


static int __kill_faulty_current_process(void);

// --------------------------

// #todo
// Criar uma rotina onde, 
// se o window server falhar, 
// tem que pedir para o init reinicializar o window server.
// #bugbug: #todo
// E se a excessão ocorrer durante a fase em ring 0 
// de um proceso em ring 3?
// #todo: Explain it better.
// Local routine!
// #todo:
// We need a global worker in process.c

// It kills the faulty process (current).
// Not valid for kernel process or init process.
static int __kill_faulty_current_process(void)
{
    // The process
    struct te_d *p;
    pid_t pid = -1;

    // The thread.
    // But the process may have more than one thread.
    struct thread_d *t;
    tid_t tid = -1;

    int isKernel = FALSE;
    int isInit = FALSE;

    // Get PID for the current process for a given core.
    // IN: core id

    pid = (pid_t) get_current_process(0);

// Get current thread for this core
    tid = (tid_t) lapic_info[0].current_tid;

    printk("Killing tid = %d\n", tid);


// Process validation
    if (pid<0 || pid >= PROCESS_COUNT_MAX)
    {
        printk("invalid pid\n");
        goto fail;
    }

// We can't close the Kernel process or the Init process
    switch (pid){

        case GRAMADO_PID_KERNEL:
            isKernel = TRUE;
            printk("GRAMADO_PID_KERNEL\n");
            //goto fail;
            break;

        case GRAMADO_PID_INIT:
            isInit = TRUE;
            printk("GRAMADO_PID_INIT\n");
            //goto fail;
            break;
        // ...
        //default:
            //break;
    };

// Process validation
// We can't close the Kernel process or the Init process.
    p = (void*) teList[pid];
    if (p->used  != TRUE){ goto fail; }
    if (p->magic != 1234){ goto fail; }

// The thread environment structure for the Kernel Process.
    if (p == TEKernelProcess)
    {
        isKernel = TRUE;
        printk("TEKernelProcess\n");
        // goto fail;
    }
// The thread environment structure for the Init Process.
    if (p == TEInitProcess)
    {
        isInit = TRUE;
        printk("TEInitProcess\n");
        // goto fail;
    }

// Thread validation
// We can't close the Init thread.
// #bugbug: Change name. The init is NOT a client application.
// It is just the first ring 3 tid and the idle thread for now.
// See: create.c
// The first thread
// The control thread of the init process.

    if (tid<0 || tid >= THREAD_COUNT_MAX)
    {
        printk("invalid tid\n");
        goto fail;
    }
// Init TID
    if (tid == INIT_TID)
    {
        printk("INIT_TID - Can't kill init tid\n");
        goto fail;
    }

// Thread validation
// We can't close the Init thread.
    t = (void*) threadList[tid];
    if (t->used  != TRUE){ 
        printk("invalid used\n");
        goto fail; 
    }
    if (t->magic != 1234){ 
        printk("invalid magic\n");
        goto fail; 
    }

    // printk("killing %s\n",t->__threadname);

// Init thread
    if (t == InitThread)
    {
        printk("InitThread - Can't kill init thread\n");
        goto fail;
    }

// Destroy the thread structure and the process structure

    if (t != InitThread)
    {
        show_reg(tid);
        show_slot(tid);

        // #ps: Necessary for GUI applications
        // destroy_thread_structure(t);       

        // #test
        t->state = DEAD;
    }

    if (isKernel != TRUE && isInit != TRUE)
    {
        destroy_process_structure(p);
    }

    return 0;

fail:
    return (int) -1;
}

// Called by x86_64_exception_handler() in exec.asm.
void x64excep_all_exceptions(unsigned long number)
{
// Quote: 'You've never failed and You won't start now'.

// Tracking irql
// Traps and Exceptions Request Level 
// (page fault, general protection fault, double fault ...)

// #todo
// We got to get the core id here.
// Because for now all the cores are using the same IDT.

// For the case the trap happned during some special irqls.
    int last_irql = lapic_info[0].irql;
    int was_running_in_r0 = -1;

    int killstatus = (int) -1;
    
    // next process.
    tid_t target_tid = INIT_TID;
    pid_t target_pid = GRAMADO_PID_INIT;


    // #debug
    printk("\n");
    printk("x64excep_all_exceptions:\n");

//
// Save context
//

    // IN: core id
    arch_save_context(0);

//
// #test:    IRQL
//

// #todo:
// The context is saved? In this case we need to check the ring we are into 
// and if check if the exception can happen in that ring or not.

    // Set current irql
    lapic_info[0].irql = IRQL_UNDEFINED;

//
// These IRQL are not related with the cr8 for now.
//

// During the initialization
    if (last_irql == IRQL_NULL){
        printk("last irql: IRQL_NULL\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_R3_THREAD_IS_RUNNING){
        printk("last irql: IRQL_R3_THREAD_IS_RUNNING\n");
        was_running_in_r0 = FALSE;
    } else if (last_irql == IRQL_R0_THREAD_IS_RUNNING){
        printk("last irql: IRQL_R0_THREAD_IS_RUNNING\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_SYSCALL_USER){
        printk("last irql: IRQL_SYSCALL_USER\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_SYSCALL_KERNEL){
        printk("last irql: IRQL_SYSCALL_KERNEL\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_TIMER_USER){
        printk("last irql: IRQL_TIMER_USER\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_TIMER_KERNEL){
        printk("last irql: IRQL_TIMER_KERNEL\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_DISPATCHER){
        printk("last irql: IRQL_DISPATCHER\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_SCHEDULER){
        printk("last irql: IRQL_SCHEDULER\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_IRQ_USER){
        printk("last irql: IRQL_IRQ_USER\n");
        was_running_in_r0 = TRUE;
    } else if (last_irql == IRQL_IRQ_KERNEL){
        printk("last irql: IRQL_IRQ_KERNEL\n");
        was_running_in_r0 = TRUE;

    // #critical: Trap inside the trap routine.
    } else if (last_irql == IRQL_TRAPS_USER){
        printk("last irql: IRQL_TRAPS_USER\n");
        was_running_in_r0 = TRUE;

    // #critical: Trap inside the trap routine.
    } else if (last_irql == IRQL_TRAPS_KERNEL){
        printk("last irql: IRQL_TRAPS_KERNEL\n");
        was_running_in_r0 = TRUE;
    } else {
        printk("last irql: Undefined IRQL\n");
        was_running_in_r0 = -1;
    };

// What was the environment during the trap?
    if (was_running_in_r0 == TRUE){
        printk("trap env: R0\n");
        lapic_info[0].irql = IRQL_TRAPS_KERNEL;
    } else if (was_running_in_r0 == FALSE){
        printk("trap env: R3\n"); 
        lapic_info[0].irql = IRQL_TRAPS_USER;
    } else {
        printk("trap env: Undefined\n");
        lapic_info[0].irql = IRQL_UNDEFINED;
    }

    // irql
    printk("irql = %d (for core 0)\n", lapic_info[0].irql);

// Get the pagefault address.
// #todo: Not tested.
    //unsigned long address=0;
    //if(number==14){
    //    asm volatile ("movq %%cr2, %0":"=r"(address):);
    //}

    //struct te_d *CurrentProcess;
    //struct thread_d  *CurrentThread;

    //Get these values using assembly inline.
    //unsigned long fault_pa=0;       //from cr2
    //unsigned long fault_pml4_pa=0;  //from cr3

    debug_print("x64excep_all_exceptions:\n");

    printk("\n");
    printk ("number: %d\n", number);

// see: clone.c    
    if (copy_process_in_progress == TRUE){
        printk("Fault while copying a process\n");
    }

//#debug: 
// We dont need this in every pagefault.
    //refresh_screen();

/*
// #todo
// Salvaremos o contexto se a fault aconteceu
// em ring3. Pois nesse caso poderemos tentar retomar a
// execução.

    if ( current_tid < 0 || 
         current_tid >= THREAD_COUNT_MAX )
    {
        panic("faults: current_tid\n");
    }

    CurrentThread = (void *) threadList[current_tid]; 

// validation
    if ( CurrentThread->used != TRUE ||  
         CurrentThread->magic != 1234 )
    {
        panic ("faults: CurrentThread validation\n");
    }

// Save the context:
// The new context is stored into blobal variables.
// We're gonna put it all into the thread structure.

    // Save the context for the current thread of the given core.
    // #bugbug: For now we are using the BSP
    arch_save_context(0);
    CurrentThread->saved = TRUE;


// Is it an user thread?
// We can easily kill an user process.

    int user_thread=FALSE;
    
    if (CurrentThread->initial_iopl == 3)
        user_thread=TRUE;


// =============

    unsigned long saved_cr2=0;
    unsigned long saved_cr3=0;
    unsigned long saved_cr4=0;

    unsigned long cr2_va=0;
    unsigned long cr2_pa=0;

    unsigned long cr3_pa=0;

// PF
    if (number=14)
    {
        asm volatile ("movq %%cr2, %0":"=a"(saved_cr2):); // va?
        asm volatile ("movq %%cr3, %0":"=a"(saved_cr3):);
        asm volatile ("movq %%cr4, %0":"=a"(saved_cr4):);

        cr2_va = (unsigned long) saved_cr2;
        
        // ?
        // Devemos usar o pml4 do kernel ou o da current thread?
        // Possivelmente o da current thread, se a fault ocorreu
        // em ring3.
        
        //if(user_thread==FALSE){
        //cr2_pa = 
          //(unsigned long) virtual_to_physical ( cr2_va, gKernelPML4Address ); 
        //}

        //if(user_thread==TRUE){
        //cr2_pa = 
          //(unsigned long) virtual_to_physical ( cr2_va, CurrentThread->pml4_VA ); 
        //}

        cr3_pa = (unsigned long) saved_cr3;

        // #todo
        // dump this info.
    }
*/


    // #debug
    // printk("x64excep_all_exceptions: {%d}\n", number);

//
// More numbers
//

    switch (number){

        // Division Error
        // Divisão por zero, ou resultado muito longo?
        // Se a falta ocoreu em ring 0, então precisamos
        // encerrar o sistema, mas se a falta aconteceu em ring3,
        // podemos simplesmente fechar o aplicativo.
        // Se ocorrer em cpl 0, terminamos o sistema.
        // Se ocorrer em cpl 3, terminamos o processo.

        // #DE – Divide Error
        // Raised when integer or floating-point division by zero occurs.
        case 0: 

            // #todo: Check if we have a registered callback in the user space.
            // #todo:
            // Treating this case is good only if the thread was running in ring 3      

            // For the page fault:
            // Sometimes we will not kill the process when a pagefault happens.
            // Normally this is managed by the page fault handler in the kernel.
            // Its used by for example by the demand paging mechanism.
            // But when we don't have a demand paging mechanism,
            // we can call the registered callback in the user space, if any.

            // Kill process
            // #bugbug: Precisamos checar o ring que o processo
            // estava no momento da falta. Se foi em ring0
            // entao temos problema.
            // 0=OK | -1 = FAIL.

            killstatus = (int) __kill_faulty_current_process();

            if (killstatus != 0)
            {
                show_reg( lapic_info[0].current_tid );
                x_panic("x64excep_all_exceptions: Coudn't kill process");
            }
            if (killstatus == 0)
            {
                // #debug
                // Not necessary
                printk("The process was killed\n");
            
                //
                // Resume init thread
                //

                // Set the INIT_TID as the next current thread.
                //current_tid = (tid_t) target_tid;
            
                // Set curren thread for this core.
                // IN: tid, core id
                set_current_thread((tid_t) target_tid, 0);

                // Count the dispatcher method.
                IncrementDispatcherCount(SELECT_DISPATCHER_COUNT);
            
                // Change the thread state.
                // MOVEMENT 4 (Ready --> Running).
                // It restores the context and update cr3. 
                // So, when returning to the caller
                // it will use the context of the target thread.
                dispatcher(DISPATCHER_CURRENT);  
            
                // Se the next current process.
                // #todo: 
                // Precisamos atualizar os contadores da proxima thread.
                // update the global variable
                // IN: pid, cpu id.
                set_current_process((pid_t)target_pid, 0);
            
                // Final message.
                printk("Resuming the init thread\n");
                refresh_screen();

                // #test
                // IN core id
                arch_restore_context(0);

                // Retorna pra assembly para efetuar iretq.
                return;
            }
            x_panic("x64excep_all_exceptions: 0"); 
            break;

        // Debug
        case 1:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 1");
            break;

        // Non-maskable Interrupt
        case 2:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 2");
            break;

        // Debug breakpoint - 3 (0x3) 
        // #todo: Accept arguments.
        // service, arg1 and arg2.
        // So, we need to put some arguments in the faults() function.
        // #todo: faults(number,arg1,arg2,arg3).
        case 3: 
            // #todo: Check if we have a registered callback in the user space.
            printk("\n");
            printk("== 3 ==\n");  

            // Save the context for the current thread of the given core.
            // #bugbug: For now we are using the BSP
            arch_save_context(0);

            //show_slots();
            show_reg( lapic_info[0].current_tid );
            refresh_screen();
            x_panic("x64excep_all_exceptions: 3"); 
            break;

        // Overflow
        case 4:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 4");
            break;

        // Bound Range Exceeded
        case 5:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 5");
            break;

        // Invalid Opcode - 6 (0x6) 
        case 6:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 6");
            break;

        // #NM – Device Not Available
        // Raised when floating-point or SIMD instructions are executed but 
        // the FPU/SIMD unit is disabled. Or not available.
        case 7: 
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 7 - No 80387");
            break;

        // Double fault
        case 8:
            // #todo: Check if we have a registered callback in the user space.
            // #ps: Double fault is a critical exception.
            // It can be caused by a stack overflow, or 
            // by a fault in the exception handler itself.
            // If this happens in ring 0, we need to panic the system.
            x_panic("x64excep_all_exceptions: 8 - DOUBLE");
            break;
        
        // Coprocessor Segment Overrun?
        case 9:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 9");
            break;

        // Invalid TSS
        case 10:
            // #todo: Check if we have a registered callback in the user space.
            // #ps: Invalid TSS is a critical exception.
            // It can be caused by a stack overflow, or 
            // by a fault in the exception handler itself.
            // If this happens in ring 0, we need to panic the system.
            x_panic("x64excep_all_exceptions: 10 - Invalid tss");
            break;

        // Segment Not Present
        case 11:
            // #todo: Check if we have a registered callback in the user space.
            x_panic("x64excep_all_exceptions: 11");
            break;

        // Stack-Segment Fault
        case 12:
            // #todo: Check if we have a registered callback in the user space.
            // #ps: Stack-Segment Fault is a critical exception.
            // It can be caused by a stack overflow, or 
            // by a fault in the exception handler itself.
            // If this happens in ring 0, we need to panic the system.
            x_panic("x64excep_all_exceptions: 12");
            break;

        // (GP) - General Protection Fault
        case 13: 

            // #todo: Check if we have a registered callback in the user space.
            // #todo:
            // Treating this case is good only if the thread was running in ring 3      

            // Kill process
            // #bugbug: Precisamos checar o ring que o processo
            // estava no momento da falta. Se foi em ring0
            // entao temos problema.
            // 0=OK | -1 = FAIL.

            killstatus = (int) __kill_faulty_current_process();

            if (killstatus != 0)
            {
                show_reg( lapic_info[0].current_tid );
                x_panic("x64excep_all_exceptions: Coudn't kill process");
            }
            if (killstatus == 0)
            {
                // #debug
                // Not necessary
                printk("The process was killed\n");
            
                //
                // Resume init thread
                //

                // Set the INIT_TID as the next current thread.
                //current_tid = (tid_t) target_tid;
            
                // Set curren thread for this core.
                // IN: tid, core id
                set_current_thread((tid_t) target_tid, 0);

                // Count the dispatcher method.
                IncrementDispatcherCount(SELECT_DISPATCHER_COUNT);
            
                // Change the thread state.
                // MOVEMENT 4 (Ready --> Running).
                // It restores the context and update cr3. 
                // So, when returning to the caller
                // it will use the context of the target thread.
                dispatcher(DISPATCHER_CURRENT);  
            
                // Se the next current process.
                // #todo: 
                // Precisamos atualizar os contadores da proxima thread.
                // update the global variable
                // IN: pid, cpu id.
                set_current_process((pid_t)target_pid, 0);
            
                // Final message.
                printk("Resuming the init thread\n");
                // refresh_screen();

                // #test
                // IN core id
                arch_restore_context(0);

                // Retorna pra assembly para efetuar iretq.
                return;
            }

            printk ("== GP ==\n");  
            //show_slots();
            //show_reg( lapic_info[0].current_tid );
            refresh_screen();
            x_panic("x64excep_all_exceptions: 13 GP"); 
            break;

        // (PF) - Page Fault
        // #todo: Com assembly inline podemos pegar cr2 e cr3.
        case 14:
  
             // #todo: Check if we have a registered callback in the user space.
            // #todo:
            // Treating this case is good only if the thread was running in ring 3      

            // For the page fault:
            // Sometimes we will not kill the process when a pagefault happens.
            // Normally this is managed by the page fault handler in the kernel.
            // Its used by for example by the demand paging mechanism.
            // But when we don't have a demand paging mechanism,
            // we can call the registered callback in the user space, if any.

            // Kill process
            // #bugbug: Precisamos checar o ring que o processo
            // estava no momento da falta. Se foi em ring0
            // entao temos problema.
            // 0=OK | -1 = FAIL.

            killstatus = (int) __kill_faulty_current_process();

            if (killstatus != 0)
            {
                show_reg( lapic_info[0].current_tid );
                x_panic("x64excep_all_exceptions: Coudn't kill process");
            }
            if (killstatus == 0)
            {
                // #debug
                // Not necessary
                printk("The process was killed\n");
            
                //
                // Resume init thread
                //

                // Set the INIT_TID as the next current thread.
                //current_tid = (tid_t) target_tid;
            
                // Set curren thread for this core.
                // IN: tid, core id
                set_current_thread((tid_t) target_tid, 0);

                // Count the dispatcher method.
                IncrementDispatcherCount(SELECT_DISPATCHER_COUNT);
            
                // Change the thread state.
                // MOVEMENT 4 (Ready --> Running).
                // It restores the context and update cr3. 
                // So, when returning to the caller
                // it will use the context of the target thread.
                dispatcher(DISPATCHER_CURRENT);  
            
                // Se the next current process.
                // #todo: 
                // Precisamos atualizar os contadores da proxima thread.
                // update the global variable
                // IN: pid, cpu id.
                set_current_process((pid_t)target_pid, 0);
            
                // Final message.
                printk("Resuming the init thread\n");
                // refresh_screen();

                // #test
                // IN core id
                arch_restore_context(0);

                // Retorna pra assembly para efetuar iretq.
                return;
            }

            printk ("== PF ==\n");  
            show_slots();
            refresh_screen();
            x_panic("x64excep_all_exceptions: 14  PF"); 
            break;

        // Intel reserved
        case 15:
            x_panic("x64excep_all_exceptions: 15 - Intel reserved");
            break;

        // #MF – x87 Floating-Point Error
        // Raised when the x87 FPU detects an error 
        // (e.g., divide-by-zero, invalid operation, overflow, underflow, precision loss, denormal operand).
        // Co-processor error on 486 and above.
        case 16:
            x_panic("x64excep_all_exceptions: 16 - Coprocessor error");
            break;

        // Alignment Check
        case 17:
            x_panic("x64excep_all_exceptions: 17");
            break;

        // Machine Check
        case 18:
            x_panic("x64excep_all_exceptions: 18");
            break;

        // Intel reserved faults
        // 19~31

        // #XM – SIMD Floating-Point Exception
        // Raised for SSE/SSE2/SIMD instructions when floating-point errors occur 
        // (similar conditions as x87 but for vectorized ops).
        case 19:
            x_panic("x64excep_all_exceptions: 19 - SIMD Floating-Point Exception");
            break;

        // 20 (#VE) Virtualization Exception. Notifies a guest OS of 
        // Extended Page Table (EPT) violations so it can handle 
        // them without a full VM exit.
        case 20: 
            x_panic("x64excep_all_exceptions: 20 Virtualization Exception"); 
            break;

        // int 21 - Intel reserved
        // 21 (#CP) Control Protection Exception. Triggered by 
        // Control-flow Enforcement Technology (CET) when a RET or 
        // indirect jump violates shadow stack or branch tracking rules.
        case 21: 
            x_panic("x64excep_all_exceptions: 21"); 
            break;

        // 22~27 - Intel Reserved
        case 22: x_panic("x64excep_all_exceptions: 22"); break;
        case 23: x_panic("x64excep_all_exceptions: 23"); break;
        case 24: x_panic("x64excep_all_exceptions: 24"); break;
        case 25: x_panic("x64excep_all_exceptions: 25"); break;
        case 26: x_panic("x64excep_all_exceptions: 26"); break;
        case 27: x_panic("x64excep_all_exceptions: 27"); break;

        // 28 (#HV) Hypervisor Injection Exception. 
        // Used by AMD SEV-SNP hypervisors to safely inject 
        // virtual interrupts or events into an encrypted guest VM.
        case 28: 
            x_panic("x64excep_all_exceptions: 28 - Hypervisor Injection Exception");
            break;

        // 29 (#VC) VMM Communication Exception. 
        // Triggered on AMD SEV-ES/SNP guests when an instruction requires 
        // hypervisor assistance via the GHCB protocol.
        case 29:
            x_panic("x64excep_all_exceptions: 29 - VMM Communication Exception");
            break;

        // 30 (#SX) Security Exception. Signals security-sensitive events 
        // on AMD processors, such as an external INIT signal attempting to 
        // reset a protected system.
        case 30: 
            x_panic("x64excep_all_exceptions: 30"); 
            break;

        // 31 - Intel reserved
        case 31: 
            x_panic("x64excep_all_exceptions: 31"); 
            break;

        default:
            x_panic("x64excep_all_exceptions: Unknown"); 
            break;
    };
    
    x_panic("x64excep_all_exceptions: Fail");
}

