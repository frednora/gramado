// ke.c
// Created by Fred Nora


#include <kernel.h>

unsigned long keGetSystemMetrics(int index)
{
    if (index <= 0){
        return (unsigned long) 0;
    }
    return (unsigned long) doGetSystemMetrics(index);
}

void keDie(void)
{
    die();
}

void keSoftDie(void)
{
    soft_die();
}

int keIsQemu(void)
{
    return (int) isQEMU();
}


// Wrapper
int keReboot(void)
{
    unsigned long Flags = 0;

    system_state = SYSTEM_RESTART;

// Call a safe implementation of this routine
// See: system.c
    return (int) do_reboot(Flags);
}

// #todo
// Explain this.
// We gotta permission to do that.
int keCloseInitProcess(void)
{
    tid_t SenderTID = 0;  // ?
    tid_t TargetTID = -1;  // Undefined

    if ((void*) InitThread == NULL){
        goto fail;
    }
    if (InitThread->magic != 1234){
        goto fail;
    }
    TargetTID = (int) InitThread->tid;

    // #debug
    printk("#test: Sending CLOSE to init.bin\n");

// Send
// IN: SenderTID, TargetTID, msg code, long1, long2
    ipc_post_message_to_tid(
        (tid_t) SenderTID, (tid_t) TargetTID, (int) MSG_CLOSE, 0, 0 );

    return 0;

fail:
    return (int) -1;
}

// Wrapper
struct te_d *keCreateProcess ( 
    struct cgroup_d *cg,
    unsigned long base_address, 
    unsigned long priority, 
    ppid_t ppid, 
    const char *name, 
    unsigned int cpl,
    unsigned long pml4_va,
    unsigned long pdpt0_va,
    unsigned long pd0_va,
    personality_t personality )
{
    struct te_d *p;   // Process structure

    p = (struct te_d *) create_process ( 
        cg,
        base_address, 
        priority, 
        ppid, 
        name, 
        cpl,
        pml4_va,
        pdpt0_va,
        pd0_va,
        personality 
    );

    if ((void*) p == NULL)
    {
        //#debug
        return NULL;
    }

    return (struct te_d *) p;
}

// Wrapper
struct thread_d *keCreateThread ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl )
{
    struct thread_d *t;

    // #todo
    t = (struct thread_d *) create_thread(
        thread_type,
        cg,
        init_rip,
        init_stack,
        pid,
        name,
        cpl
    );

    if ((void*) t == NULL){
        // #debug
        return NULL;
    }

    return (struct thread_d *) t;
}



// Called by main to execute the first process
// Never returns.
int ke_x64ExecuteInitialProcess(int cpu_id)
{
    serial_printk("ke_x64ExecuteInitialProcess:\n");

    // #ps: Called only during the initialization of the BSP.
    // APs have a different initialization routine.
    if (cpu_id == 0){
        I_x64ExecuteInitialProcess(cpu_id);
    } else { 
        panic ("ke_x64ExecuteInitialProcess: cpu_id\n");
    }

    return (int) -1;
}


// Called by I_initKernelComponents().
// Levels:
// [1:3:0]
// [1:3:1]
// [1:3:2]
int keInitializeIntake(void)
{
    //int Status = FALSE;

    //PROGRESS("keInitializeIntake:\n");

    init_dispatch();
    init_scheduler(0);
    init_ts();  // Task switching support
    init_processes();
    init_threads();    

// #todo: 
// Init IPC and Semaphore.

    //ipc_init();
    //create_semaphore(); 

    queue = NULL;  // #deprecated ?


// #ps
// We have printk only after the runtime initialization

/*
#ifdef BREAKPOINT_TARGET_AFTER_KE
    printk ("#breakpoint: after keInitializeIntake");
    die();
#endif
*/

    return TRUE;
}

