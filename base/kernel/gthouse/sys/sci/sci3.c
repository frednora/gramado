// sci3.c - Interrupt 0x83
// (System Call Interface).
// System Service Dispatcher.
// Handlers for the system interrupts.
// Created by Fred Nora


#include <kernel.h>

// This routine was called by the interrupt handler in x64sc.c.
// Getting requests from ring3 applications via systemcalls.
// :: Services in mod0.

// Level 3 interface
void *sci3 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 )
{

// Thread
    struct thread_d *t;
    tid_t CurrentTID = -1;

// Process
    struct te_d *te;
    pid_t CurrentPID = -1;
 

    // Get PID for the current process for a given core.
    // IN: core id

    CurrentPID = (pid_t) get_current_process(0);

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

    CurrentTID = (tid_t) lapic_info[lapic_info_id].current_tid;

    //debug_print("sci3: [TODO]\n");

    // Global counter for syscalls.
    g_profiler_ints_syscall_counter++;


// #test
// ---------------------------------
    if (CurrentTID<0 || CurrentTID >= THREAD_COUNT_MAX)
    { 
        return NULL;
    }
    t = (struct thread_d *) threadList[CurrentTID];
    if ((void*) t == NULL)
        return NULL;
    if (t->magic != 1234)
        return NULL;
    // Increment stime.
    // see: x64cont.c
    t->transition_counter.to_supervisor++;
    // Antecipando, ja que fica dificil
    // fazer isso na saida por enquanto.
    t->transition_counter.to_user++;
// ---------------------------------

// permission
    if (CurrentPID<0 || CurrentPID >= PROCESS_COUNT_MAX){
        panic("sci3: CurrentPID\n");
    }
    te = (struct te_d *) teList[CurrentPID];
    if ((void*) te == NULL){
        debug_print("sci3: p\n");
        panic("sci3: p\n");
    }
    if ( te->used != TRUE || te->magic != 1234 ){
        debug_print("sci3: te validation\n");
        panic("sci3: te validation\n");
    }


//
// Not implemented yet
//


// #test
// hvcall for paravirtualization

    panic("sci83: hvcall for paravirtualization #todo\n");


/*
// 43 - Create an empty file
// See: fs.c
    if (number == 43)
    {
        if ((void*) arg2 == NULL)
            return NULL;
        return (void *) sys_create_empty_file((const char *) arg2);
        //return (void *) sys_create_empty_directory((const char *) a2);
    }
// 44 - Create an empty directory
// See: fs.c
    if (number == 44)
    {
        if ((void*) arg2 == NULL)
            return NULL;
        return (void *) sys_create_empty_directory((const char *) arg2);
        //return (void *) sys_create_empty_directory((const char *) a2);
    }
*/

    return NULL;

//-------------------------------------
//--

fail:
    return NULL;
}

