// sci1.c - Interrupt 0x81
// (System Call Interface).
// System Service Dispatcher.
// Handlers for the system interrupts.
// Created by Fred Nora


#include <kernel.h>

// This routine was called by the interrupt handler in x64sc.c.
// Getting requests from ring3 applications via systemcalls.
// :: Services in mod0.

// Level 1 interface
void *sci1 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 )
{

// Thread
    struct thread_d *t;  // thread
    tid_t CurrentTID = -1;

// Process
    struct te_d *te;     // thread environment
    pid_t CurrentPID = -1;

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

    CurrentTID = (tid_t) lapic_info[lapic_info_id].current_tid;

    // Get PID for the current process for a given core.
    // IN: core id

    CurrentPID = (pid_t) get_current_process(0);

    debug_print("sci1: [TODO]\n");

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
        panic("sci1: CurrentPID\n");
    }
    te = (struct te_d *) teList[CurrentPID];
    if ((void*) te == NULL){
        debug_print("sci1: te\n");
        panic("sci1: te\n");
    }
    if ( te->used != TRUE || te->magic != 1234 ){
        debug_print("sci1: te validation\n");
        panic("sci1: te validation\n");
    }


//
// Not implemented yet
//

    return NULL;

//-------------------------------------
//--

fail:
    return NULL;
}

