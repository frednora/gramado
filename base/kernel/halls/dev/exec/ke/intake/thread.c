// thread.c
// Created by Fred Nora.

#include <kernel.h>

// List of all threads.
// The master registry of all threads.
unsigned long threadList[THREAD_COUNT_MAX];


struct thread_d  *InitThread;  // The thread for the Init Process


// #test
struct thread_d *LastReusableThread = NULL;


//
// The current thread global variable.
//

// ------

tid_t foreground_thread=0;
tid_t special_reader=0;
// ------

//
// == Private functions: Prototypes ================
//

// Worker for create_thread
static void __ps_initialize_thread_common_elements(struct thread_d *t);

// worker for create_thread.
static void 
__ps_setup_x64_context ( 
    struct thread_d *t, 
    unsigned int cpl,
    unsigned long init_stack,
    unsigned long init_rip );


static struct thread_d *create_thread_imp ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl );

//
// =========================================================
//


// Create thread object
struct thread_d *threadObject(void)
{
    struct thread_d *t_obj;

    t_obj = (void *) kmalloc(sizeof(struct thread_d));
    if ((void *) t_obj == NULL){
        return NULL;
    }
    memset( t_obj, 0, sizeof(struct thread_d) );

    return (struct thread_d *) t_obj;
}


struct thread_d *thread_alloc(void)
{
    struct thread_d *t;

    if (LastReusableThread != NULL)
    {
        if (LastReusableThread->used == TRUE && 
            LastReusableThread->magic == THREAD_STOCK)
        {
            t = LastReusableThread;
            LastReusableThread = NULL;

            // Reinitialize
            memset(t, 0, sizeof(struct thread_d));
            t->used  = TRUE;
            t->magic = THREAD_MAGIC;

            printk("thread_alloc: REUSING\n");

            return t;
        }
    }

    printk("thread_alloc: NOT REUSING\n");

    return (struct thread_d *) threadObject();
}



// Worker
static void __ps_initialize_thread_common_elements(struct thread_d *t)
{
// #ps: Not cheching the pointer

    register int i=0;
    struct msg_d  *tmp;

    t->kobj._type = ObjectTypeThread;
    t->kobj._class = ObjectClassKernelObject;
    t->kobj.flags = 0;

//
// == Wait support ==================
//

    // Thread->wait4pid =

// Waiting reason
    // t->wait_reason = WAIT_REASON_NULL;

    t->flags = 0;

//
// == Message support ============
//

// #todo
// Devemos adiar inicialização desses elementos relativos 
// a mensagens.

// ======================

// For the msg_d structure.
// see: window.h

// Clear the message queue.
    for ( i=0; i<MSG_QUEUE_MAX; ++i ){ t->MsgQueue[i] = 0; };
    t->MsgQueueHead = 0;
    t->MsgQueueTail = 0;

// Create all the 32 pointers for the messages
    for (i=0; i<MSG_QUEUE_MAX; ++i){
        tmp = (struct msg_d *) kmalloc( sizeof(struct msg_d) );
        if ((void*) tmp == NULL){
            panic("__ps_initialize_thread_common_elements: tmp");
        }
        memset( tmp, 0, sizeof(struct msg_d) );

        tmp->opaque_window = NULL;
        tmp->msg = 0;
        tmp->long1 = 0;
        tmp->long2 = 0;
        tmp->long3 = 0;
        tmp->long4 = 0;

        tmp->used = TRUE;
        tmp->magic = 1234;

        // Coloca o ponteiro que criamos na lista de ponteiros.
        t->MsgQueue[i] = (unsigned long) tmp;
    };

// Message control
    t->msgctl.block_on_empty = FALSE;
    t->msgctl.block_in_progress = FALSE;
    t->msgctl.miss_count = 0;
    t->msgctl.has_event_from_ds = FALSE;
// ===================================

// ----------------------------------------
// Sleep
    t->Deferred.sleep_in_progress = FALSE;

// -------------------------
// Exit
    t->Deferred.exit_in_progress = FALSE;
    t->Deferred.exit_code=0;

// ----------------------------------------
// Callback support
    t->callback_in_progress = FALSE;
    t->cb_r3_address = 0;
    t->is_alertable = FALSE;

// ----------------------------------------
// Signal support
    t->signal_in_progress = FALSE;
    
    //#todo: Initialize the structures for sigaction[]

    //int si=0;
    //for (si=0; si<32; si++)
    //    t->sig_handlers[32] = (unsigned long) 0;
// #remember: t->signal |= 1<<(signal-1);
    //t->signal = 0;
    //t->umask = 0;

// ------------------
    // More ?
}

// =======================================
// local
// low level worker
// do not check parameters validation

static void 
__ps_setup_x64_context ( 
    struct thread_d *t, 
    unsigned int cpl,
    unsigned long init_stack,
    unsigned long init_rip )
{

// #ps: Do not check the pointer

// cpl
    if (cpl != RING0 && cpl != RING3){
        panic ("__ps_setup_x64_context: Invalid cpl\n");
    }

//
// == Context support =============================================
//

// (Machine dependent)
// We need a worker routine for that thing.
// #todo
// A stack frame vai depender do iopl.
// Stack frame.
// #todo: Usar uma estrutura de contexto.
// ss (0x20 | 3)
// cs (0x18 | 3)
// rflags for ring3: (0x3200).

    // ring 0
    if (cpl == RING0)
    {
        t->cpl = (unsigned int) 0;
        t->previous_cpl = (unsigned int) 0;

        t->rflags_initial_iopl = (unsigned int) 0;
        t->rflags_current_iopl = (unsigned int) 0;

        // Stack frame for ring 0
        t->context.ss     = 0x10;
        t->context.rsp    = (unsigned long) init_stack; 
        t->context.rflags = (unsigned long) 0x0202;    // #caution
        t->context.cs     = 0x8; 
        t->context.rip    = (unsigned long) init_rip; 

        // (0x10 | 0)
        t->context.ds = 0x10; 
        t->context.es = 0x10; 
        t->context.fs = 0x10; 
        t->context.gs = 0x10; 
    }

    // ring 3
    if (cpl == RING3)
    {
        t->cpl = (unsigned int) 3;
        t->previous_cpl = (unsigned int) 3;

        //#see: weak protection for threads in ring 3.
        t->rflags_initial_iopl = (unsigned int) 3;
        t->rflags_current_iopl = (unsigned int) 3;

        // Stack frame for ring 3 (Including the extra bits)
        t->context.ss     = 0x23;    
        t->context.rsp    = (unsigned long) init_stack; 
        t->context.rflags = (unsigned long) 0x3202;    // #caution
        t->context.cs     = 0x1B; 
        t->context.rip    = (unsigned long) init_rip; 

        // (0x20 | 3)
        t->context.ds = 0x23; 
        t->context.es = 0x23; 
        t->context.fs = 0x23; 
        t->context.gs = 0x23; 
    }

//
// Common
//

// This is used by the flower thread
    t->initial_rip = (unsigned long) init_rip; 

// General purpose registers.
// We can pass something to the application using r8~15.
    t->context.rax = 0;
    t->context.rbx = 0;
    t->context.rcx = 0;
    t->context.rdx = 0;

    t->context.rsi = 0;
    t->context.rdi = 0;

    t->context.rbp = 0;

    t->context.r8 = 0;
    t->context.r9 = 0;
    t->context.r10 = 0;
    t->context.r11 = 0;
    t->context.r12 = 0;
    t->context.r13 = 0;
    t->context.r14 = 0;
    t->context.r15 = 0;

    //Thread->tss = current_tss;

// The context was not saved during the task switch yet
    t->context_saved = FALSE;
}

int destroy_thread_structure(struct thread_d *thread)
{
    struct thread_d *tmp;
    tid_t TID = -1;

    if ((void*) thread == NULL)
        goto fail;
    if (thread->used != TRUE)
        goto fail;
// Valid for MAGIC=1234 or MAGIC=4321

// #todo
// Remove it from teList[] based on index=pid.
    TID = (pid_t) thread->tid;
    if (TID < 0)
        goto fail;
    if (TID >= THREAD_COUNT_MAX)
        goto fail;
    
    tmp = (struct thread_d *) threadList[TID];
    if (thread != tmp){
        goto fail;
    }

// Destroy the structure.
// #todo: We can erase the whole structure.
// #ps: Reuse structures inside the kernel
// can be dangeours. But maybe we ca do it in some cases.

    thread->magic = 0;
    thread->used = FALSE;
    thread = NULL;
    return 0;

fail:
    return (int) -1;
}

// Try to reuse the thread structure.
int gc_thread_structure(struct thread_d *thread)
{
    if ((void*) thread == NULL)
        goto fail;
    
    // ...

    return 0;
fail:
    return (int) -1;
}

// helper
// Thread stats
unsigned long GetThreadStats(tid_t tid, int index)
{
    struct thread_d *t;

// Parameters
    if (tid < 0 || tid >= THREAD_COUNT_MAX)
    {
        return 0;
    }
    if (index < 0){
        return 0;
    }

// Structure
    t = (void *) threadList[tid];
    if ((void *) t == NULL){
        return 0; 
    }
    if (t->magic != 1234){
        return 0;
    }

// See: 
// https://en.wikipedia.org/wiki/Processor_affinity
// ...
 
    switch (index){
        case 1:  return (unsigned long) t->tid;    break;
        case 2:  return (unsigned long) t->tgid;   break;  // PID
        case 3:  return (unsigned long) t->type;   break;
        case 4:  return (unsigned long) t->state;  break;
        case 5:  return (unsigned long) t->plane;  break;
        // #todo: Not used. 
        case 6:
            return 0;
            break;

        // Em qual processador a thread esta rodando no momento.
        case 7:
            return (unsigned long) t->current_processor;
            break;

        // #deprecated
        case 8: 
            break;

        // #deprecated
        case 9: 
            break;

        // pml4_PA: 
        // Phisical address of the pml4 table for the curren thread.
        // #bugbug: We don't wanna share this information with 
        // all the callers.
        case 10:
            return 0;
            //return (unsigned long) t->pml4_PA;  
            break; 
        
        // The initial privilege level.
        // only 2 bits
        case 11:
            return (unsigned long) (t->rflags_initial_iopl & 3);  
            break; 

        case 12:  return (unsigned long) t->base_priority;  break; 
        case 13:  return (unsigned long) t->priority;  break;

        case 14:
            return (unsigned long) 0;
            //return (unsigned long) t->pagefaultCount;
            break;          

        case 15:  return (unsigned long) t->is_preemptable;  break;
        case 16:  return (unsigned long) t->context_saved;   break;

        // 17~20: heap and stack.

        case 17:  return (unsigned long) t->HeapStart;   break;
        case 18:  return (unsigned long) t->StackStart;  break;
        case 19:  return (unsigned long) t->HeapSize;    break;
        case 20:  return (unsigned long) t->StackSize;   break;

        case 21:  return (unsigned long) t->step;  break;
        case 22:  return (unsigned long) t->initial_time_ms;  break;
        case 23:  return (unsigned long) t->total_time_ms;  break;
        case 24:  return (unsigned long) t->quantum;  break;
        case 25:  return (unsigned long) t->quantum_limit_max;  break;
        case 26:  return (unsigned long) t->standbyCount;  break;
        case 27:  return (unsigned long) t->runningCount;  break;
        case 28:  return (unsigned long) t->runningCount_ms;  break;
        case 29:  return (unsigned long) t->readyCount;  break;
        case 30:  return (unsigned long) t->ready_limit;  break;
        case 31:  return (unsigned long) t->waitingCount;  break;
        case 32:  return (unsigned long) t->waiting_limit; break;
        case 33:  return (unsigned long) t->blockedCount;  break;
        case 34:  return (unsigned long) t->blocked_limit;  break;
        case 35:  return (unsigned long) t->ticks_remaining;  break;
        
        // 36~40: Profiler.
        
        case 36:  
            return (unsigned long) t->profiler_percentage_running;
            break;
        case 37:
            return (unsigned long) t->profiler_percentage_running_res;
            break;
        case 38:
            return (unsigned long) t->profiler_percentage_running_mod;
            break;
        case 39:
            return (unsigned long) t->profiler_ticks_running;
            break;
        case 40:
            return (unsigned long) t->profiler_last_ticks;
            break;

        // The current privilege level
        // #bugbug
        // It doesn't make sense.
        case 41:
            panic("GetThreadStats: 41");
            //return (unsigned long) t->current_iopl;
            break;
        
        case 42:
            return 0;  // #todo: signal?
            break;
        case 43:
            return 0;  // #todo: umask?
            break;
        
        //#todo
        //default:
            //break;
    };

    return 0;
}

// Get thread name
// + Copy the name into the given address.
// + Return the name size in bytes.
int get_thread_name(tid_t tid, char *buffer)
{
    struct thread_d  *t;
    char *name_buffer = (char *) buffer;

// Parameters
    if (tid < 0 || tid >= THREAD_COUNT_MAX)
    {
        goto fail;
    }
    if ((void*) buffer == NULL){
        goto fail;
    }

// Structure
    t = (struct thread_d *) threadList[tid]; 
    if ((void *) t == NULL){
        goto fail;
    }
    if ( t->used != TRUE || t->magic != 1234 )
    {
        goto fail;
    }

// #bugbug: We need another version of this funcion that
// uses kernel_strcpy_safe insted of strcpy

// Copy 64 bytes
    strcpy(name_buffer, (const char *) t->__threadname);
    // kernel_strcpy_safe(name_buffer, t->threadName_len, (const char *) t->__threadname);

// Return the lenght
    return (int) t->threadName_len;
fail:
    return (int) (-1);
}


// find_ready_thread:
// Probe for the first ready thread into the global list.
// OUT:
// Return a pointer to the found thread

struct thread_d *find_ready_thread(void)
{
    struct thread_d  *t;
    register int i=0;

    for (i=0; i<THREAD_COUNT_MAX; ++i)
    {
        t = (void *) threadList[i];
        if ((void *) t != NULL)
        {
            if ( t->used == TRUE && 
                 t->magic == 1234 && 
                 t->state == READY )
            {
                return (struct thread_d *) t;
            }
        }
    };

    return NULL;  // Fail
}

// OUT:
// > Thread state if the function works.
// > -1 if the function fails.
thread_state_t GetThreadState(struct thread_d *thread)
{
// Parameter
    if ((void *) thread == NULL){
        goto fail;
    }
    if (thread->used != TRUE){
        goto fail;
    }
    return (thread_state_t) thread->state;

fail:
    return (thread_state_t) -1;
}

// OUT:
// > Thread type if the function works.
// > -1 if the function fails.
thread_type_t GetThreadType(struct thread_d *thread)
{
// Parameter
    if ((void *) thread == NULL){
        goto fail;
    }
    if (thread->used != TRUE){
        goto fail;
    }
    return (thread_type_t) thread->type;
fail:
    return (thread_type_t) -1;
}

// Set the current TID for a given core
void SetCurrentTID(tid_t tid, int lapic_info_id)
{
    if (lapic_info_id < 0)
        return;
    if (lapic_info_id >= NR_CPUS)
        return;

    lapic_info[lapic_info_id].current_tid = (tid_t) tid;
}

// Get the current TID for a given core
tid_t GetCurrentTID(int lapic_info_id)
{
    if (lapic_info_id < 0)
        return (tid_t) -1;
    if (lapic_info_id >= NR_CPUS)
        return (tid_t) -1;

    return (tid_t) lapic_info[lapic_info_id].current_tid;
}

struct thread_d *get_thread_by_tid(tid_t tid)
{
    struct thread_d *t;

    if (tid < 0 || tid >= THREAD_COUNT_MAX){
        return NULL;
    }
    t = (void *) threadList[tid];

    return (void *) t;
}

// Get the structure pointer
void *GetCurrentThreadForThisCore(int lapic_id)
{
    tid_t tid;

// Parameter:
    if (lapic_id<0)
        return NULL;
    if (lapic_id >= NR_CPUS)
        return NULL;

    tid = lapic_info[lapic_id].current_tid;

    if (tid < 0)
        return NULL;
    // ...
    return (void*) get_thread_by_tid(tid);
}

// Get the structure pointer
void *GetIdleThreadForThisCore(int lapic_id)
{
    tid_t tid;

// Parameter:
    if (lapic_id<0)
        return NULL;
    if (lapic_id >= NR_CPUS)
        return NULL;

    tid = lapic_info[lapic_id].idle_tid;

    if (tid < 0)
        return NULL;
    // ...
    return (void*) get_thread_by_tid(tid);
}


// Get the structure pointer
void *GetForegroundThread(void)
{
    if (foreground_thread < 0)
        return NULL;
    // ...
    return (void*) get_thread_by_tid(foreground_thread);
}

// Get the pointer for the flower thread 
// of the current Display server application.
void *GetDSThread(void)
{
    tid_t ws_tid = -1;

    if (DisplayServerInfo.initialized != TRUE){
        return NULL;
    }
    ws_tid = (tid_t) DisplayServerInfo.tid;

    return (void*) get_thread_by_tid(ws_tid);
}

// thread_select_for_execution:
// Change the state to 'Standby'.
// MOVIMENT 1, (Initialized --> Standby).
// It means that the thread is waiting to enter in the READY state.
// Normally a thread is in Standby when it will run for the first time.
// Taskswitch routine will probe for threads in Standby and will spawn them.
// Change the state to 'Standby'.
// MOVIMENT 1, (Initialized --> Standby).

void thread_select_for_execution(struct thread_d *Thread)
{
    if ((void *) Thread == NULL){
        debug_print ("thread_select_for_execution: Thread fail\n");
        return;
    }
    schediSelectForExecution(Thread);
}

void thread_show_profiler_info (void)
{
    struct thread_d *thread;
    register int i=0;

    printk ("\n");

    for (i=0; i<THREAD_COUNT_MAX; i++)
    {
        thread = (struct thread_d *) threadList[i];
        if ((void *) thread != NULL)
        {
            if (thread->used == TRUE && thread->magic == 1234)
            {
                printk ("tid=%d totalp=%d last_ticks=%d ( %d percent ) name={%s} \n", 
                    thread->tid,
                    profiler_ticks_limit,
                    thread->profiler_last_ticks,
                    thread->profiler_percentage_running,
                    thread->name_address );
            }
        }
    };
}

unsigned long thread_get_profiler_percentage(struct thread_d *thread)
{
    if ((void *) thread == NULL){
        panic ("thread_get_profiler_percentage: thread\n");
    }
    return (unsigned long) thread->profiler_percentage_running;
}

// Called by timer.c.
// #todo: Explain it better.
int thread_profiler(int service, int lapic_id)
{
    struct thread_d  *Idle;
    struct thread_d  *__current;
    struct thread_d  *__tmp;
    register int i=0;
    unsigned long __total = 0; //todas inclusive idle.

// safety
    if (service < 0)
    {
       // msg?
       return -1;
    }

// Parameter:
    if (lapic_id<0)
        return -1;
    if (lapic_id >= NR_CPUS)
        return -1;


// #todo
// We need to get the idle thread for this core
    Idle = (struct thread_d *) UPProcessorBlock.IdleThread;
    if ((void *) Idle == NULL){
        panic("thread_profiler: Idle\n");
    }
    if (Idle->magic != 1234){
        panic("thread_profiler: Idle validation\n");
    }

// Current thread
    __current = (struct thread_d *) GetCurrentThreadForThisCore(lapic_id);
    if ((void *) __current == NULL){
        panic ("thread_profiler: __current\n");
    }
    if (__current->magic != 1234){
        panic ("thread_profiler: __current validation\n");
    }

// Service
    switch (service)
    {
        // Increment current thread.
        case 1:
            __current->profiler_ticks_running++;
            return 0;
            break;

        // Finalize?
        // Trabalha no profiler de todas as threads.
        case 2:
            for (i=0; i<THREAD_COUNT_MAX; i++)
            {
                __tmp = (struct thread_d *) threadList[i];
                
                if ((void *) __tmp != NULL)
                {
                    if ( __tmp->used == TRUE && __tmp->magic == 1234 )
                    {
                        // Salva a contagem dessa thread 
                        // para consulta futura.
                        __tmp->profiler_last_ticks = 
                            __tmp->profiler_ticks_running;
                        
                        // zera a contagem dessa thread,
                        __tmp->profiler_ticks_running = 0;
                        
                        __tmp->profiler_percentage_running_res = 
                            (__tmp->profiler_last_ticks / profiler_ticks_limit );
                        
                        __tmp->profiler_percentage_running_mod = 
                            (__tmp->profiler_last_ticks % profiler_ticks_limit );    
                        
                        __tmp->profiler_percentage_running = 
                            (__tmp->profiler_percentage_running_mod / (profiler_ticks_limit/100) );
                    }
                }  
            };

            // Todas menos a Idle.
            // (system usage)
            profiler_percentage_all_normal_threads = 
                (100 - Idle->profiler_percentage_running );
            
            // Idle state.
            profiler_percentage_idle_thread = 
                Idle->profiler_percentage_running ;
            
            return 0;  // ok done

            break;

        //...

        default:
            break;
    };

// Salva a contagem de vezes que 
// a thread rodou durante o período.

    return -1;
}

// sci0: Service 911
int sys_notify_event(tid_t caller_tid, tid_t target_tid, int event_number)
{
    struct thread_d *target_thread;
    int fIsDisplayServer = FALSE;

// -----------------------------------------------------
// Caller
    if (target_tid < 0 || target_tid >= THREAD_COUNT_MAX)
        return -1;
    target_thread = (struct thread_d *) threadList[target_tid];
    if ((void*)target_thread == NULL)
        return -1;
    if (target_thread->magic != 1234)
        return -1;


// Is caller the display sever?
    if (DisplayServerInfo.initialized == TRUE)
    {
        if (DisplayServerInfo.tid == caller_tid)
            fIsDisplayServer = TRUE;
    }

// Option
    switch (event_number){

    // Block on empty
    case 8000:
        printk("sys_notify_event: 8000\n");
        if (fIsDisplayServer == TRUE)
            target_thread->msgctl.has_event_from_ds = TRUE;
        break;
    // Do not block on empty
    case 8001:
        if (fIsDisplayServer == TRUE)
            target_thread->msgctl.has_event_from_ds = FALSE;
        break;

    default:
        return -1;
        break;
    };

    return 0;
}

// sci0: Service 912
// IN:
// + caller tid
// + option number
// + extra value number

int sys_msgctl(tid_t caller_tid, int option, int extra_value)
{
    struct thread_d *caller_thread;
    int fIsDisplayServer = FALSE;

    // #debug
    //printk("sys_msgctl: %d\n", option);

// -----------------------------------------------------
// Caller
    if (caller_tid != lapic_info[0].current_tid)
        return -1;
    if (caller_tid < 0 || caller_tid >= THREAD_COUNT_MAX)
        return -1;
    caller_thread = (struct thread_d *) threadList[caller_tid];
    if ((void*)caller_thread == NULL)
        return -1;
    if (caller_thread->magic != 1234)
        return -1;

/*
// Is it the display sever?
    if (DisplayServerInfo.initialized == TRUE)
    {
        if (DisplayServerInfo.tid == caller_tid)
            fIsDisplayServer = TRUE;
    }
*/

// Option
    switch (option){

    // Block on empty
    case 1000:
        printk("sys_msgctl: 1000\n");
        caller_thread->msgctl.block_on_empty = TRUE;
        break;
    // Do not block on empty
    case 1001:
        caller_thread->msgctl.block_on_empty = FALSE;
        break;

    // ...

//
// Input flags 
//

// By setting THREAD_WANTS_TAB, you’re telling the kernel: 
// “Don’t consume TAB at the display server level — deliver it directly 
// to this thread’s input queue.”
    case 2000:  // The app wants to receive the TAB key as input.
        //printk("sys_msgctl: 2000\n");
        caller_thread->msgctl.input_flags |= THREAD_WANTS_TAB; 
        break; 
    case 2001:  // The app does not want to receive the TAB key as input.
        caller_thread->msgctl.input_flags &= ~THREAD_WANTS_TAB;
        break;

    case 2002:  // The app wants to receive the ESCAPE key as input.
        //printk("sys_msgctl: 2002\n");
        caller_thread->msgctl.input_flags |= THREAD_WANTS_ESC; 
        break; 
    case 2003:  // The app does not want to receive the ESCAPE key as input.
        caller_thread->msgctl.input_flags &= ~THREAD_WANTS_ESC;
        break;

    // ...

    default:
        return -1;
        break;
    };

    return 0;
}

// Exit a thread.
// Set a flat to exit the thread in the right moment.
int exit_thread(tid_t tid)
{
    struct thread_d *Idle;
    struct thread_d *Thread;

    if (tid < 0 || tid >= THREAD_COUNT_MAX)
    {
        goto fail;
    }

// Is the idle thread for uni- processor a valid one?
    Idle = (struct thread_d *) UPProcessorBlock.IdleThread;
    if ((void *) Idle == NULL){
        panic ("exit_thread: Idle\n");
    }
    if (Idle->magic != 1234){
        panic ("exit_thread: Idle validation\n");
    }
// Are we trying to exit the init thread?
    if (tid == Idle->tid){
        panic ("exit_thread: We can't kill the Idle thread\n");
    }

// Get thread structure
    Thread = (void *) threadList[tid];
    if ((void *) Thread == NULL){
        printk ("exit_thread: Thread doesn't exist\n");
        goto fail;
    }
    if (Thread->magic != 1234){
        printk ("exit_thread: Thread validation \n");
        goto fail;
    }

// Set the flat to exit the thread in the right moment
    Thread->Deferred.exit_in_progress = TRUE;
    return 0;

fail:
    return (int) -1;
}

// Exit current thread
// #todo: cpuid as parameter
int exit_current_thread(void)
{

    // #todo: cpuid as parameter
    tid_t tid = lapic_info[0].current_tid;

    if (tid < 0)
        goto fail;
    if (tid >= THREAD_COUNT_MAX){
        goto fail;
    }
    return (int) exit_thread(tid);

fail:
    return (int) -1;
}

// copy_thread_struct:
// Clona uma thread.
// Usado no suporte a fork e execução de novos processos.
// OUT:
// Pointer for the clone.

struct thread_d *copy_thread_struct(struct thread_d *thread)
{
    struct thread_d *father;
    struct thread_d *clone;

// Counters
    //int w=0;
    //int q=0;

    debug_print("copy_thread_struct:\n");

    // A thread que vai ser copiada.
    father = thread;
    if ((void *) father == NULL){
        panic ("copy_thread_struct: father\n");
    }
    if (father->magic != 1234){
        debug_print("copy_thread_struct: father validation\n");
              panic("copy_thread_struct: father validation\n");
    }

    thread_type_t FatherType = father->type;

    if (FatherType == THREAD_TYPE_NULL)
        FatherType = THREAD_TYPE_NORMAL;

// #todo
// Aqui, na hora de criar o nome, vamos dar
// um nome personalizado pra não ficar tudo igual.
    //char new_name[32];

// IN: 
// cgroup, window,
// initial eip, initial stack, 
// pid, thread name.

// #bugbug
// Bad parameters,
// eip and stack are '0'
// This way the routine will fail.

// Como isso eh uma rotina de clonagem entao podemos usar
// os valores atuais da thread original
    // thread->eip
    // thread->esp

// #todo:We need a better name
// use a buffer for that
    // char nameBuffer[32];

// #bugbug
// Não podemos herdar o rip e o rsp.
// porque as threads terão espaço de endereçamento diferentes
// e uma não poderá acessar a pilha da outra.

    /*
    if (rip == 0){
        panic ("copy_thread_struct: rip");
    }
    */

    /*
    if (rsp == 0){
        panic ("copy_thread_struct: rsp");
    }
    */

// #bugbug
// Conferir quem é o pai owner pid dessa thread.

    //father->ownerPID or current_process ??

// #todo
// for now we can copy only threads in ring 3.

    unsigned int father_cpl = (unsigned int) father->cpl;
    if (father_cpl != RING3)
        panic("copy_thread_struct: father_cpl != RING3\n");


    // #debug
    debug_print("copy_thread_struct: create thread\n");

    clone = 
        (struct thread_d *) create_thread ( 
                                FatherType,
                                NULL,  
                                0,  // initial rip 
                                0,  // initial rsp
                                father->tgid,  // PID
                                "clone-thread",
                                father_cpl );

// The copy
    if ((void *) clone == NULL){
        debug_print ("copy_thread_struct: clone\n");
        panic       ("copy_thread_struct: clone\n");
    }
    if (clone->magic != 1234){
        debug_print ("copy_thread_struct: clone validation\n");
        panic       ("copy_thread_struct: clone validation\n");
    }

//
// Saving ...
//

// Type, class, base priority and priority.
    clone->type = father->type;
    clone->_class = father->_class;
    clone->base_priority = father->base_priority; 
    clone->priority = father->priority;


// 
// CPU info
//

    clone->current_processor = father->current_processor;
    // ...

//
// Input
//

// #importante
// Esse momento eh critico.
// dependendo do estado da thread ele pode n�o rodar.
// ou ela pode rodar e falhar por n�o esta pronta,
// vamos testar op��es.

// Blocking just for safety. The caller will change it.
    clone->state = BLOCKED;  

//Apenas Initialized, pois a fun��o SelectForExecution
//seleciona uma thread para a execu��o colocando ela no
//state Standby.

// #todo: 
// ISSO DEVERIA VIR POR ARGUMENTO
    clone->plane = father->plane;

//
// cpl
//

// #bugbug
// for now we can only copy threads in ring 3.

    unsigned int clone_cpl = (unsigned int) clone->cpl;
    if (clone_cpl != RING3){
        panic("copy_thread_struct: clone_cpl != RING3\n");
    }

    clone->previous_cpl = father->previous_cpl;


//
// iopl
//
    clone->rflags_initial_iopl = 
        (unsigned int) father->rflags_initial_iopl;
    clone->rflags_current_iopl = 
        (unsigned int) father->rflags_current_iopl;

// #bugbug
// For now we can only accept weak protection for threads in ring 3.

    if ( clone->rflags_initial_iopl != 3 ){
        panic ("copy_thread_struct: clone rflags_initial_iopl\n");
    }

    //if ( clone->rflags_current_iopl != 3 ){
    //    panic ("copy_thread_struct: clone rflags_current_iopl\n");
    //}

// Is the context saved or not?
    clone->context_saved = (int) father->context_saved;

// Is it preemptable or not?
    clone->is_preemptable = (int) father->is_preemptable;  

	//Heap and Stack.
	//Thread->Heap;
	//Thread->HeapSize;
	//Thread->Stack;
	//Thread->StackSize;

// Temporizadores. 
// step - Quantas vezes ela usou o processador no total.

//
// == Jiffies ==============
//

    clone->step = 0;

    clone->quantum           = father->quantum; 
    clone->quantum_limit_min = father->quantum_limit_min;
    clone->quantum_limit_max = father->quantum_limit_max;

    if (clone->quantum < QUANTUM_MIN){ clone->quantum = QUANTUM_MIN; }
    if (clone->quantum > QUANTUM_MAX){ clone->quantum = QUANTUM_MAX; }

    if (clone->quantum_limit_min < QUANTUM_MIN){
        clone->quantum_limit_min = QUANTUM_MIN;
    }
    if (clone->quantum_limit_max > QUANTUM_MAX){
        clone->quantum_limit_max = QUANTUM_MAX;
    }

// --------------------------

    clone->standbyCount = 0;

// runningCount - Tempo rodando antes de parar.
    clone->runningCount = 0;
    clone->runningCount_ms = 0;

// readyCount - Tempo de espera para retomar a execução.
    clone->readyCount = 0; 
    clone->ready_limit = father->ready_limit;

    clone->waitingCount = 0;
    clone->waiting_limit = father->waiting_limit;

// blockedCount - Tempo bloqueada.
    clone->blockedCount = 0;
    clone->blocked_limit = father->blocked_limit;

    clone->scheduledCount = 0; 

    // Sleep
    clone->Deferred.sleep_in_progress = FALSE;
    clone->Deferred.desired_sleep_ms = 0;

    // Wait
    clone->has_pending_event = FALSE;
    clone->wait_reason = WAIT_REASON_NULL;

// Not used now. But it works fine.
    clone->ticks_remaining = father->ticks_remaining; 

    clone->initial_time_ms = father->initial_time_ms;
    clone->total_time_ms   = father->total_time_ms;

// --------------------------

// --------------------------
// Callback support
    clone->callback_in_progress = FALSE;
    clone->cb_r3_address = 0;
    clone->is_alertable = FALSE;

// --------------------------
// Signal
// Sinais para threads.
    clone->signal_in_progress = FALSE;
    //clone->signal = 0;
    //clone->umask = 0;


// #todo: 
// Essa parte � dependente da arquitetura i386.
// Poder� ir pra outro arquivo.

// init_stack:
// O endere�o de in�cio da pilha � passado via argumento.
// Ent�o quem chama precisa alocar mem�ria para a pilha.
// @todo: Podemos checar a validade dessa pilha ou � problema 
// na certa.

// init_eip:
// O endere�o in�cio da sess�o de c�digo da thread � 
// passado via argumento. Ent�o quem chama essa rotina 
// deve providendiar um endere�o v�lido.
// Obs: init_eip Aceita endere�os inv�lidos pois a thread 
// fecha nesses casos por PG fault. Mas o sistema pode travar 
// se for a �nica thread e um �nico processo. 

	//if( init_stack == 0 ){ ... }
	//if( init_eip == 0 ){ ... }

// Contexto x86 usado pela thread.

// #todo
// We gotta check all these values bellow.

    // ss (0x20 | 3)
    // cs (0x18 | 3)

// Stack frame
    clone->context.ss = 
        (unsigned short) (father->context.ss & 0xFFFF);    // RING 3
    clone->context.rsp = 
        (unsigned long) father->context.rsp;   // wrong
    clone->context.rflags = 
        (unsigned long) father->context.rflags;
    clone->context.cs = 
        (unsigned short) (father->context.cs & 0xFFFF);
    clone->context.rip = 
        (unsigned long) father->context.rip;   // wrong 

// Initial address
    clone->initial_rip = 
        (unsigned long) father->initial_rip; 

// check iopl
    int cpl=-1;
    cpl = (int) (clone->context.cs & 0xFF);
    cpl = (int) (cpl & 3);
    if (cpl != 3){
        panic("copy_thread_struct: cpl\n");
    }

// #bugbug:
// We need the initial stack address
// (0x20 | 3)

    clone->context.ds = father->context.ds; 
    clone->context.es = father->context.es; 
    clone->context.fs = father->context.fs; 
    clone->context.gs = father->context.gs; 

// General purpose
    clone->context.rax = father->context.rax;
    clone->context.rbx = father->context.rbx;
    clone->context.rcx = father->context.rcx;
    clone->context.rdx = father->context.rdx;
    clone->context.rsi = father->context.rsi;
    clone->context.rdi = father->context.rdi;
    clone->context.rbp = father->context.rbp;
    clone->context.r8  = father->context.r8;
    clone->context.r9  = father->context.r9;
    clone->context.r10 = father->context.r10;
    clone->context.r11 = father->context.r11;
    clone->context.r12 = father->context.r12;
    clone->context.r13 = father->context.r13;
    clone->context.r14 = father->context.r14;
    clone->context.r15 = father->context.r15;

//
// TSS
//
    // #todo
    // clone->tss = thread->tss;

//cpu.
	//Thread->cpuID = 0;
	//Thread->confined = 0;
	//Thread->CurrentProcessor = 0;
	//Thread->NextProcessor = 0;

// #todo: 
// O processo dono da thread precisa ter um diretório 
// de páginas válido.

// #bugbug
// Page Directory. (#CR3).
// Estamos usando o page directory do processo.
// Page directory do processo ao qual a thread pertence.

    //clone->DirectoryPA = thread->DirectoryPA; 
    //clone->DirectoryVA = thread->DirectoryVA;

    //ServiceTable ..
    //Ticks ...
    //DeadLine ... 

	//Thread->PreviousMode  //ring???
	//Thread->idealprocessornumber
	//Thread->event

// ORDEM:
// O que segue é referenciado com pouca frequência.

    clone->waitingCount = father->waitingCount;  //Tempo esperando algo
    clone->blockedCount = father->blockedCount;  //Tempo bloqueada

// The 'thread environment' structure. (fka process)
// Same as the father.
    clone->te = father->te; 

	//Thread->window_station

// Resource management
// #todo: 
// The thread needs to have the same cg of its process.
	//Thread->cg = cg; // cgroup via argument
    //Thread->cg = clone->te->cg;

	//Thread->control_menu_procedure
	//Thread->wait4pid =

// Wait reason
    // clone->wait_reason = WAIT_REASON_NULL;

    clone->flags = 0;

//...
//@todo:
//herdar o quantum do processo.
//herdar a afinidade do processo.(cpu affinity) 

// #bugbug: why?
    clone->Deferred.exit_code = father->Deferred.exit_code;

//
// #debug
//

/*
	show_slot (thread->tid);
	show_reg (thread->tid);
	show_slot (clone->tid);
	show_reg (clone->tid);
	while(1){}
*/
    
// Returning the pointer for the clone
    return (struct thread_d *) clone;
}


//
// $
// CREATE THREAD
//

/*
 * create_thread:
 *     Create a thread.
 * #todo: 
 * O processo ao qual o thread vai ser atribu�do deve ser passado 
 * via argumento, se o argumento for nulo, ent�o usa-se o 
 * processo atual como dono do thread.
 * Obs: Essa rotina deve fazer a inicializa��o da parte independente
 * da arquitetura e chamar as rotinas referentes � inicializa���es
 * dependentes da arquitetura, que ficar�o em outro diret�rio.
 * IN:
 *     @todo: Esses argumentos presisam ser melhorados.
 * OUT:
 *     Retorno do tipo ponteiro de estrutura.
 *     Retorna o endere�o da estrutura da thread.
 *     Retorna NULL se der errado.
 * 2015 - Created by Fred Nora.
 * 2021 - 64bit version
 */
// #todo
// Incluir o 'ring' como parâmetro.
// Isso vai ajudar a função decidir quais seletores de segmento usar.
// #todo
// This is gonna be the wrapper for this routine.
// This wrapper will call two workers:
// The first routine will create the objet itself and
// setup all the machine independent elements.
// The second one will setup all the machine dependent elements.

// Main worker for thread creation
// #ps: The init_rip depends on the thread's type.

// Create thread (implementation)
static struct thread_d *create_thread_imp ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl )
{
    struct thread_d  *Thread;
    struct te_d *Process;

// Empty slot
    struct thread_d *Empty;
    pid_t ProcessID = -1;
// Counter
// see: thread.h
    int i = (int) USER_THRESHOLD_TID;
    struct rect_d *r;

    // #debug
    printk ("create_thread:\n");

//======================================
// check parameters

    // cgroup
    // #todo: The thread needs to have the same cg of its process.
    if ((void*) cg == NULL){
        debug_print ("create_thread: cg\n");
    }

// #bugbug
// Nao podemos usar isso aqui porque a rotina declonagem
// chama essa funçao mas reconfigura esse valor logo em seguida.

    //if( init_rip == 0 ){
    //    panic ("create_thread: [ERROR] init_rip\n");
    //}

// #bugbug
// Nao podemos usar isso aqui porque a rotina de clonagem
// chama essa funçao mas reconfigura esse valor logo em seguida.

    //if( init_stack == 0 ){
    //    panic ("create_thread: [ERROR] init_stack\n");
    //}

// PID
    if (pid < 0){
        printk("create_thread: pid\n");
        return NULL;
    }
// name
    if ((void*) name == NULL){
        printk("create_thread: name\n");
        return NULL;
    }
    if ( *name == 0 ){
        printk("create_thread: *name\n");
        return NULL;
    }
// cpl
    if ( cpl != RING0 && cpl != RING3 ){
        printk("create_thread: Invalid cpl\n");
        return NULL;
    }

//======================================
// #bugbug:
// Checking the current thread for the current core.
// Actually this is irrelevant.

/*
// #suspended:
    if ( lapic_info[0].current_tid < 0 || 
         lapic_info[0].current_tid >= THREAD_COUNT_MAX )
    {
        printk ("create_thread: current_tid\n");
        goto fail;
    }
*/

//
// Process
//

    // PID
    ProcessID = (pid_t) pid;
    if (ProcessID < 0 || ProcessID >= PROCESS_COUNT_MAX)
    {
        printk("create_thread: ProcessID");
        return NULL;
    }
    // Structure
    Process = (void *) teList[ProcessID]; 
    if ((void *) Process == NULL){
        printk("create_thread: Process\n");
        return NULL;
    }
    if (Process->used != TRUE){
        printk("create_thread: Process->used\n");
        return NULL;
    }
    if (Process->magic != 1234){
        printk("create_thread: Process->magic\n");
        return NULL;
    }

//
// Thread
//

// Create thread structure
    //Thread = (void *) threadObject();  // #ps old 
    Thread = (void *) thread_alloc();  // #ps testing
    if ((void *) Thread == NULL){
        printk("create_thread: Thread\n");
        return NULL;
    }

    // Current processor
    // #todo:
    // We need to receive this id as a parameter
    Thread->current_processor = -1;  // Not initialized

    // Affinity processors: (Only on these ones)
    Thread->affinity_processor[0] = -1;  // Not initialized
    Thread->affinity_processor[1] = -1;  // Not initialized
    Thread->affinity_processor[2] = -1;  // Not initialized
    Thread->affinity_processor[3] = -1;  // Not initialized

//
// type
//

    if (thread_type == THREAD_TYPE_SYSTEM){
        Thread->type = THREAD_TYPE_SYSTEM;
    } else {
        Thread->type = THREAD_TYPE_NORMAL;
    };

    Thread->_class = THREAD_CLASS_NULL;

// The thread is been created, but the structure is not 
// fully initialized yet.
    Thread->state = THREAD_STATE_CREATED;

// Initializing the common basic elements. (Local worker)
    __ps_initialize_thread_common_elements((struct thread_d *) Thread);

// ======================================
// Loop.
// Vamos gerar um TID válido.

    // It starts in the base index for user threads.
    i = (int) USER_THRESHOLD_TID;
    int Cycle=0;

try_next_slot:

    // Try 3 times
    if (Cycle >= 3){
        printk("create_thread: No more slots\n");
        return NULL;
    }

// Get empty thread structure pointer.
// Not empty
// Voltamos.

    Empty = (void *) threadList[i];

    if ((void *) Empty != NULL)
    {
        // Recomeça o loop na base para id de usuarios.
        i++;
        if (i >= THREAD_COUNT_MAX)
        {
            i = (int) USER_THRESHOLD_TID;  
           Cycle++; 
        }
        
        goto try_next_slot;
    }

// ======================================
// THREAD IDENTIFIERS

// Index: Now we have an index number
    Thread->tid = (tid_t) i;
// ======================================

// Belongs to this thread environment (process)
    Thread->te = (void *) Process;      // thread environment structure
    Thread->tgid = (tgid_t) ProcessID;  // PID

// =====================================
// Window
// #bugbug: 
// Its not necessary for all the threads,
// or maybe we can pass the parameters type and state.
// For example: The init process do not need one.
// #ps: Maybe it can be a kind of 'communitacion window',
// just like in DDE.

    // Thread->window = (struct WND_d *) windowCreateObject();
    Thread->window = 
        (struct WND_d *) window_create0( 
            Thread->tid, 
            0, 0, 100, 100, 
            COLOR_BLUE 
    );

// =====================================


// Thread name
// #test 64 bytes max.

    Thread->name_address = (unsigned long) name;
    //strcpy( Thread->__threadname, (const char *) name );
    kernel_strcpy_safe( Thread->__threadname, 64, (const char *) name );


//
// Priority
//

// Base priority is static.
// Priority is dynamic.
// Normal threads starts with boost disabled.

    if (Thread->type == THREAD_TYPE_SYSTEM){
        Thread->base_priority = (unsigned long) PRIORITY_SYSTEM_BALANCED;
        Thread->priority = (unsigned long) PRIORITY_SYSTEM_BALANCED;
        Thread->disable_boost = FALSE;
    } else {
        Thread->base_priority = (unsigned long) PRIORITY_NORMAL_BALANCED;
        Thread->priority = (unsigned long) PRIORITY_NORMAL_BALANCED;
        Thread->disable_boost = TRUE;
    };

// Quantum - Time slice
    Thread->quantum_limit_min = QUANTUM_MIN; 
    Thread->quantum_limit_max = QUANTUM_MAX; 
    if (Thread->type == THREAD_TYPE_SYSTEM){
        Thread->quantum = QUANTUM_SYSTEM_BALANCED;
    } else {
        Thread->quantum = QUANTUM_NORMAL_BALANCED;
    };

// Initializing values.
// For ring0 stack address we will use the value found in the TSS,
    Thread->HeapStart = 0;
    Thread->HeapSize = 0;
    Thread->StackStart = 0;
    Thread->StackSize = 0;

// Paging
    Thread->pml4_VA  = (unsigned long ) Process->pml4_VA;
    Thread->pml4_PA  = (unsigned long ) Process->pml4_PA;
    Thread->pdpt0_VA = (unsigned long ) Process->pdpt0_VA; 
    Thread->pdpt0_PA = (unsigned long ) Process->pdpt0_PA; 
    Thread->pd0_VA   = (unsigned long ) Process->pd0_VA; 
    Thread->pd0_PA   = (unsigned long ) Process->pd0_PA; 

// Page fault information
    Thread->PF.in_pf = FALSE;  // Not in a pf routine
    Thread->PF.pf_counter = 0;

//
// Security
//

// #todo
// Include these element into the thread structure.

// ====

    Thread->plane = FOREGROUND_THREAD;

// ==============
// Surface rectangle

    r = (struct rect_d *) kmalloc(sizeof(struct rect_d));
    if ((void*) r == NULL){
        panic("create_thread: r\n");
    }
    memset( r, 0, sizeof(struct rect_d) );

    r->left = 0;
    r->top  = 0;
    r->width  = 50; 
    r->height = 50;
    r->dirty = FALSE; 
    r->used = TRUE;
    r->magic = 1234;
    Thread->surface_rect = r;

// Input model
    Thread->input_mode = IM_MESSAGE_INPUT;

// ??
// Explain it better.
    Thread->_protected = FALSE;

// This thread can be preempted
    Thread->is_preemptable = PREEMPTABLE;

// Initialize the IRQL for this thread.
// #remember: We compare this with the core's irql.
    Thread->irql = IRQL_NULL;

    Thread->link = NULL;
    Thread->is_linked = FALSE;

//
// == Time support ============
//

// Temporizadores. 

// step:
// Quantas vezes ela usou o processador no total. 
// Quantas vezes ela já rodou no total.
// How many jiffies. total_jiffies.

    Thread->step = 0;

// Credits:
// O acumulo de creditos gera incremento de quantum.
    Thread->credits = 0;

    Thread->standbyCount = 0;

    Thread->runningCount = 0;
    Thread->runningCount_ms = 0;

    Thread->_end_quantum_requested = FALSE;

    Thread->readyCount  = 0; 
    Thread->ready_limit = QUANTUM_MAX;

    Thread->waitingCount  = 0;
    Thread->waiting_limit = QUANTUM_MAX;

    Thread->blockedCount  = 0; 
    Thread->blocked_limit = QUANTUM_MAX;

    // Sleep
    Thread->Deferred.sleep_in_progress = FALSE;
    Thread->Deferred.desired_sleep_ms = 0;

    // Wait
    Thread->has_pending_event = FALSE;
    Thread->wait_reason = WAIT_REASON_NULL;

// How many times it was scheduled
    Thread->scheduledCount=0;

// Not used now. But it works fine.
    Thread->ticks_remaining = 1000; 

    Thread->initial_time_ms = get_milliseconds();
    Thread->total_time_ms = 0;

// ===================================

// Transition counter
    Thread->transition_counter.to_supervisor = 0;
    Thread->transition_counter.to_user = 0;

//
// == Context support ================
//

// Call the second worker to setup all the machine dependent elements.
// Just like the context et al.
// The contexts needs its own structure.

// ring 0
    if (cpl == RING0)
    {
        __ps_setup_x64_context( 
            (struct thread_d *) Thread,
            RING0,
            (unsigned long) init_stack,
            (unsigned long) init_rip 
        );
    }

// ring 3
    if (cpl == RING3)
    {
        __ps_setup_x64_context( 
            (struct thread_d *) Thread,
            RING3,
            (unsigned long) init_stack,
            (unsigned long) init_rip 
        );
    }

// cpu

    //Thread->cpuID = 0;
    //Thread->confined = 0;
    //Thread->CurrentProcessor = 0;
    //Thread->NextProcessor = 0;

//ServiceTable ..
//Ticks ...
//DeadLine ... 

    //Thread->PreviousMode  //ring???
    //Thread->idealprocessornumber
    //Thread->event


//
// Finalization
//

// #todo
// At the end we initialize the fields used with less frequency.

//@todo:
//herdar o quantum do processo.
//herdar a afinidade do processo.(cpu affinity) 

// #todo: 
// Incrementar a contagem de threads no processo.
    //Process->threadCount++;

    Thread->next = NULL;  // Navigation
    if ( Thread->tid < 0 || Thread->tid >= THREAD_COUNT_MAX )
        panic("create_thread: Thread->tid\n");
    threadList[ Thread->tid ] = (unsigned long) Thread;
    Thread->used = TRUE;
    Thread->magic = THREAD_MAGIC;
// ===================================================

//
// Thread counter
//

// #importante
// Contador de threads
// Vamos atualizar o contador de threads, 
// pois mais uma thread existe, mesmo que n�o esteja rodando ainda.

    //ProcessorBlock.threads_counter++;
    UPProcessorBlock.threads_counter++;

// limits 

    //if ( ProcessorBlock.threads_counter >= THREAD_COUNT_MAX )
    if (UPProcessorBlock.threads_counter >= THREAD_COUNT_MAX){
        panic ("create_thread: [FAIL] UPProcessorBlock.threads_counter \n");
    }

    Thread->state = INITIALIZED;  // << New state

    // #debug
    // debug_print ("create_thread: Done\n");
    // printk ("create_thread: Done\n");

    return (void *) Thread;  // Return the pointer

fail:
    return NULL;
}



struct thread_d *create_thread ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl )
{
    struct thread_d *thread;

    thread = (struct thread_d *) create_thread_imp(
        thread_type,
        cg,
        init_rip,
        init_stack,
        pid,
        name,
        cpl
    );

    SInitInfo.threads_created++;

    return (struct thread_d *) thread;
}


//
// $
// INITIALIZATION
//

/*
 * init_threads:
 *     Inicializa o thread manager.
 *     Inicializa as estruturas e vari�veis 
 *     que lidam com threads.
 */
// Called by keInitializeIntake() in ke.c

int init_threads(void)
{
    register int i=0;

    debug_print("init_threads:\n");

// Globais

// Número de threads no processador.
    //ProcessorBlock.threads_counter = 0;
    UPProcessorBlock.threads_counter = (int) 0;

    lapic_info[0].idle_tid = 0;  //
    lapic_info[0].current_tid = 0;  //
    //...

// #todo: 
// Porque essas variáveis usam o termo 'task'?
// task é sinonimo de process.

// Variáveis usadas na inicialização de uma nova tarefa.

// #todo: 
// Há mais variáveis para serem inicializadas??!!

//
// Clear thread lists.
//

// normal threads
    i=0;
    while (i < THREAD_COUNT_MAX){
        threadList[i] = (unsigned long) 0; 
        i++;
    };

// i/o threads
    //i=0;
    //while ( i < THREAD_COUNT_MAX ){
    //    io_threadList[i] = (unsigned long) 0; 
    //    i++;
    //};

// interactive threads
    //i=0;
    //while ( i < THREAD_COUNT_MAX ){
    //    interactive_threadList[i] = (unsigned long) 0; 
    //    i++;
    //};

    // ...

    g_use_event_responder = TRUE;

    return 0;
}

//
// End
//

