// x64spawn.c
// Archtecture dependent routines for spawning a thread.
// Created by Fred Nora

#include <kernel.h>  

static int __spawn_eoi_is_necessary = FALSE;

//
// == Private functions: Prototypes =======
//


static void 
__spawn_enter_kernelmode( 
    int eoi, 
    unsigned long entry_va,
    unsigned long rsp0_va );

static void 
__spawn_enter_usermode( 
    int eoi, 
    unsigned long entry_va, 
    unsigned long rsp3_va );

static int __spawn_is_eoi_needed(void);

static void __spawn_load_pml4_table(unsigned long phy_addr);
static void __spawn_thread_by_tid_imp(tid_t tid);

//=====================


// Called by pit.c
// EOI is necessary because we are 
// in the middle of a timer IRQ handler.
void spawn_set_eoi_state(void)
{
    __spawn_eoi_is_necessary = TRUE;
}

// EOI is not necessary anymore
void spawn_reset_eoi_state(void)
{
    __spawn_eoi_is_necessary = FALSE;
}

// local
static void __spawn_load_pml4_table(unsigned long phy_addr)
{
    asm volatile ("movq %0, %%cr3"::"r"(phy_addr));
}

// local
static int __spawn_is_eoi_needed(void)
{
    return (int) __spawn_eoi_is_necessary;
}

// ------------------------
// RING 0:
// Do not check parameters.
static void 
__spawn_enter_kernelmode( 
    int eoi,                 // do we need eoi ? TRUE or FALSE. 
    unsigned long entry_va,  // Entry point
    unsigned long rsp0_va )  // Stack pointer
{
// #todo: This feature is suspended.

// This is the entry point of the new thread
    unsigned long EntryPoint = (unsigned long) entry_va;
    unsigned long RING0_RSP  = (unsigned long) rsp0_va;

    printk("__spawn_enter_kernelmode: entry point %x\n", EntryPoint);

    // #debug
    //printk("EntryPoint:  %x \n",EntryPoint);
    //printk("RING0_RSP: %x \n",RING0_RSP);
    //while(1){}

    if (CONFIG_ALLOW_RING0_THREAD_SPAWN == 1)
    {
        debug_print("__spawn_enter_kernelmode: spawn RING0\n");
        printk     ("__spawn_enter_kernelmode: spawn RING0 \n");
    }

    if (CONFIG_ALLOW_RING0_THREAD_SPAWN != 1)
    {
        debug_print("__spawn_enter_kernelmode: spawn RING0\n");
        panic      ("__spawn_enter_kernelmode: spawn RING0 not supported yet\n");
    }

    if (eoi == TRUE)
    {
        // PIC EOI
        asm volatile ("movb $0x20, %al \n");
        asm volatile ("outb %al, $0x20 \n");

        // APIC EOI
        if (CONFIG_NO_SMP != 1)
        {
            local_apic_eoi_00();  // This one is valid for all the cores.
            //local_apic_eoi(0);  // BSP
        }
    }


// Running normal thread in ring 0
    lapic_info[0].irql = IRQL_R0_THREAD_IS_RUNNING;

// When you iretq back into Ring 0, the processor only requires:
// + RIP (instruction pointer)
// + CS (code segment selector)
// + RFLAGS (flags register)
// But we need to set up SS and RSP registers correctly before the jump, 
// otherwise the thread won’t have a valid stack segment or pointer 
// when it starts running.

    // #todo
    // We need to review the stack frame for ring0
    // only for ring 0 threads with iopl 0.
    // Interrupts enabled for the thread that is not the first.

    // #bugbug
    // We are facing a #GP (trap 13).
    // CPU detects a protection violation.
    // Common causes:
    // + Invalid segment selector loaded into CS, SS, DS, ES, FS, or GS.
    // + Stack segment mismatch: SS doesn’t match privilege level or isn’t present.
    // + Bad descriptor in GDT/LDT: selector points to 
    //   a descriptor with wrong type, DPL, or not present.
    // + Instruction privilege violation: 
    //   executing a privileged instruction at the wrong CPL.
    // + Alignment check (if AC flag is set).

    // If 0x8 (CS) or 0x10 (SS) aren’t valid descriptors in your GDT, iretq will trigger #GP.
    // If SS=0x10 isn’t a writable data segment with DPL=0 and present=1, the CPU will fault.
    // If CS=0x8 isn’t a code segment with DPL=0 and present=1, the CPU will fault.
    // If you accidentally cleared DS/ES/FS/GS to 0, and then your thread executes 
    // an instruction that implicitly uses one of them, you can fault too.


/*
Debugging checklist:

Dump GDT entries for 0x8 and 0x10. Confirm:
  Base = 0, Limit = 0xFFFFF (or 4GB), Granularity = 1.
  Type = Code (for 0x8), Data (for 0x10).
  DPL = 0, Present = 1.
  Check SS: Must be a valid Ring 0 data segment.
  Check CS: Must be a valid Ring 0 code segment.
  Check DS/ES/FS/GS: 
  Don’t leave them pointing to null descriptors. Set them to 0x10 as well.
*/

// #bugbug
// CS=0x08 is not a valid 64‑bit code descriptor (L=1, DB=0, G=1).
// SS=0x10 is not a valid data descriptor (L=0, DB=1, G=1).
// Stack pointer misalignment: 
//   RSP must be 16‑byte aligned before iretq. 
//   Misalignment can trigger #GP when entering Ring 0.
// Error code: The #GP error code will tell you 
// which selector caused the fault (0x08, 0x10, etc.).

/*
    asm volatile ( 
        " movq $0, %%rax   \n" 
        " mov $0x10, %%ax  \n"
        " mov %%ax, %%ds   \n" 
        " mov %%ax, %%es   \n" 
        " mov %%ax, %%fs   \n" 
        " mov %%ax, %%gs   \n"
        " mov %%ax, %%ss   \n"  // kernel data selector
        " movq %0, %%rax   \n"  // entry
        " movq %1, %%rsp   \n"  // rsp0
        " movq $0, %%rbp   \n" 
        " pushq $0x0202    \n"  // Stack frame: RFLAGS
        " pushq $0x8       \n"  // Stack frame: CS
        " pushq %%rax      \n"  // Stack frame: RIP
        " iretq            \n" :: "D"(EntryPoint), "S"(RING0_RSP) );
*/

// Entry point of the thread, and the RSP it will have right after iretq.
// For a normal C function, make RSP 16n+8 at entry (as if a call had pushed
// a return address). The caller can pass: ((top & ~0xFUL) - 8)

/*
asm volatile (
    " cli                  \n"
    " movw $0x10, %%ax     \n"   // kernel data selector
    " movw %%ax, %%ds      \n"
    " movw %%ax, %%es      \n"
    " movw %%ax, %%fs      \n"
    " movw %%ax, %%gs      \n"
    " movq %1, %%rsp       \n"   // switch to the thread's stack (rsi)
    " pushq $0x10          \n"   // SS
    " pushq %1             \n"   // RSP after iretq (rsi)
    " pushq $0x202         \n"   // RFLAGS (IF=1, bit 1 reserved=1)
    " pushq $0x08          \n"   // CS (64-bit ring 0 code, L=1)
    " pushq %0             \n"   // RIP (rdi)
    " xorq  %%rbp, %%rbp   \n"
    " iretq                \n"
    :
    : "D"(EntryPoint), "S"(RING0_RSP)
    : "rax", "memory" );
*/

    asm volatile ( 
        " movq $0, %%rax  \n" 
        " mov $0x10, %%ax  \n"
        " mov %%ax, %%ds  \n" 
        " mov %%ax, %%es  \n" 
        " mov %%ax, %%fs  \n" 
        " mov %%ax, %%gs  \n"
        " mov %%ax, %%ss  \n"  // kernel data selector
        " movq %0, %%rax  \n"  // entry
        " movq %1, %%rsp  \n"  // rsp0
        " movq $0, %%rbp  \n" 
        " pushq $0x10     \n"  // Stack frame: SS ring 0
        " pushq %%rsp     \n"  // Stack frame: RSP ring 0
        " pushq $0x0202   \n"  // Stack frame: RFLAGS
        " pushq $0x8      \n"  // Stack frame: CS
        " pushq %%rax     \n"  // Stack frame: RIP
        " iretq           \n" :: "D"(EntryPoint), "S"(RING0_RSP) );


// Paranoia
    PROGRESS("__spawn_enter_kernelmode: -- iretq fail ----\n");
    panic ("__spawn_enter_kernelmode: [ERROR] iretq fail\n");
}

// ------------------------
// RING 3:
// Do not check parameters.
// This is the entry point of the new thread
// Probably created by a ring 3 process.
// This is the stack pointer for the ring 3 thread.
// Probably given by a ring 3 process.
static void 
__spawn_enter_usermode( 
    int eoi,                 // do we need eoi ? TRUE or FALSE. 
    unsigned long entry_va,  // Entry point
    unsigned long rsp3_va )  // Stack pointer.
{
    unsigned long EntryPoint = (unsigned long) entry_va;
    unsigned long RING3_RSP  = (unsigned long) rsp3_va;
    int fOption1 = TRUE;

// Necessary
    if (eoi == TRUE)
    {
        // PIC EOI
        asm ("movb $0x20, %al \n");
        asm ("outb %al, $0x20 \n");

        // APIC EOI
        if (CONFIG_NO_SMP != 1)
        {
            local_apic_eoi_00();  // This one is valid for all the cores.
            //local_apic_eoi(0);  // BSP
        }
    }

// Running normal thread in ring 3
    lapic_info[0].irql = IRQL_R3_THREAD_IS_RUNNING;

// #todo
// Let's have more options here.
// This way can setup the register in a personalized way.
    if (fOption1 == TRUE){

    // #bugbug
    // Only for ring 3 with iopl 3. weak protection.
    // 0x3202: Interrupts enabled for the thread that is not the first.
    asm volatile ( 
        " movq $0, %%rax  \n" 
        " mov %%ax, %%ds  \n" 
        " mov %%ax, %%es  \n" 
        " mov %%ax, %%fs  \n" 
        " mov %%ax, %%gs  \n" 
        " movq %0, %%rax  \n"  // entry
        " movq %1, %%rsp  \n"  // rsp3
        " movq $0, %%rbp  \n" 
        " pushq $0x23     \n"  // Stack frame: SS
        " pushq %%rsp     \n"  // Stack frame: RSP
        " pushq $0x3202   \n"  // Stack frame: RFLAGS
        " pushq $0x1B     \n"  // Stack frame: CS
        " pushq %%rax     \n"  // Stack frame: RIP
        " iretq           \n" :: "D"(EntryPoint), "S"(RING3_RSP) );

    // } else if (...) {
    } else {

    // #bugbug
    // Only for ring 3 with iopl 3. weak protection.
    // 0x3202: Interrupts enabled for the thread that is not the first.
    asm volatile ( 
        " movq $0, %%rax  \n" 
        " mov %%ax, %%ds  \n" 
        " mov %%ax, %%es  \n" 
        " mov %%ax, %%fs  \n" 
        " mov %%ax, %%gs  \n" 
        " movq %0, %%rax  \n"  // entry
        " movq %1, %%rsp  \n"  // rsp3
        " movq $0, %%rbp  \n" 
        " pushq $0x23     \n"  // Stack frame: SS
        " pushq %%rsp     \n"  // Stack frame: RSP
        " pushq $0x3202   \n"  // Stack frame: RFLAGS
        " pushq $0x1B     \n"  // Stack frame: CS
        " pushq %%rax     \n"  // Stack frame: RIP
        " iretq           \n" :: "D"(EntryPoint), "S"(RING3_RSP) );

    };

// Paranoia
    PROGRESS("__spawn_enter_usermode: -- iretq fail ----\n");
    panic ("__spawn_enter_usermode: [ERROR] iretq fail\n");
}

//
// $
// SPAWN
//

//-------------------------------------
// __spawn_thread_by_tid_imp:
// main worker.
// Spawn a new thread.
// The flag 'new_clone' indicates this is the flower thread
// of a clone process that is running for the first time.
static void __spawn_thread_by_tid_imp(tid_t tid)
{
    tid_t TargetTID = (tid_t) (tid & 0xFFFFFFFF);
    struct thread_d *target_thread;

//
// Target thread
//

    if (TargetTID < 0 || TargetTID >= THREAD_COUNT_MAX)
    {
        printk("__spawn_thread_by_tid_imp: TargetTID=%d", TargetTID );  
        keDie();
    }
    target_thread = (void *) threadList[TargetTID]; 
    if ((void *) target_thread == NULL)
    {
        printk("__spawn_thread_by_tid_imp: target_thread, TargetTID={%d}", 
            TargetTID );  
        keDie();
    }
    if ( target_thread->used != TRUE || target_thread->magic != 1234 )
    {
        panic("__spawn_thread_by_tid_imp: target_thread validation\n");
    }

// Check tid validation
    if (target_thread->tid != TargetTID){
        panic("__spawn_thread_by_tid_imp: target_thread->tid validation\n");
    }

// State: Needs to be in Standby.
    if (target_thread->state != STANDBY){
        printk("__spawn_thread_by_tid_imp: TID={%d} not in Standby\n", TargetTID );
        keDie();
    }

// Saved? If the context is saved, so it's not the first time.
    if (target_thread->context_saved == TRUE){
        printk ("__spawn_thread_by_tid_imp: Saved TID={%d}\n", TargetTID );
        keDie();
    }

// Is it a new clone?
    if (target_thread->new_clone == TRUE){
        debug_print("__spawn_thread_by_tid_imp: Spawning the flower thread of a new clone\n");
    }

//
// Initializing
//

    target_thread->context_saved = FALSE;  // Not saved yet

// No deferred actions required
    target_thread->Deferred.sleep_in_progress = FALSE;
    target_thread->Deferred.exit_in_progress = FALSE;

// ??
// More checks ?
// Prepare some elements.
// #todo
// Talvez ja exista um worker para essa rotina.

    target_thread->standbyCount = 0;
    target_thread->standbyCount_ms = 0;
    target_thread->runningCount = 0;
    target_thread->runningCount_ms = 0;
    target_thread->readyCount = 0;
    target_thread->readyCount_ms = 0;
    target_thread->waitingCount = 0;
    target_thread->waitingCount_ms = 0;
    target_thread->blockedCount = 0;
    target_thread->blockedCount_ms = 0;
    // ...

// Initial jiffie
// Spawn time.
    target_thread->initial_jiffy = (unsigned long) jiffies;
// How much ticks untill now?
    target_thread->step = 0;
    target_thread->initial_time_ms = 0;
    target_thread->total_time_ms = 0;


// Linked list.
// Schedule the next thread. The init thread.
    target_thread->next = (void *) InitThread; 

//
// MOVEMENT 2 (Standby --> Running).
//

    if (target_thread->state == STANDBY)
    {
        target_thread->state = RUNNING;
        
        // #bugbug
        // #todo
        // We have some overflow issues to resolve.
        
        //queue_insert_data ( 
        //    queue, 
        //    (unsigned long) Target, 
        //    QUEUE_RUNNING );
    }

// Destrava o mecanismo de taskswitch.
// Destrava o Scheduler.
// #ps: It's done at the system initialization
// We dont need to do it again. 
    set_taskswitch_status(UNLOCKED);
    scheduler_unlock(); 

// Paranoia: Check state.
    if (target_thread->state != RUNNING){
        printk ("__spawn_thread_by_tid_imp: State TID={%d}\n", TargetTID );
        keDie();
    }

// Is it a valid 'thread environment'?
    if ((void*) target_thread->te == NULL){
        panic("__spawn_thread_by_tid_imp: target_thread->te\n");
    }

// Pegamos o pid.
// #bugbug: 
// Talvez o ponteiro t->process nao foi devidamente inicializado.

// Get the thread group id.
// Also known as 'thread environment id' (fka PID)
    pid_t cur_teid = (pid_t) target_thread->tgid;
    if ( cur_teid < 0 || cur_teid >= PROCESS_COUNT_MAX )
    {
        panic("__spawn_thread_by_tid_imp: cur_teid\n");
    }

// #important
// The current process will be the owner pid
    // IN: pid, core id
    set_current_process(cur_teid, 0);

    struct te_d *p; // the process structure
    p = (struct te_d *) teList[cur_teid];
    if ((void*)p != NULL)
    {
        if (p->magic == 1234)
        {
            p->state = PROCESS_RUNNING;
            // ...
        }
    }

// -------------------------------------

// Set current thread for this core
// IN: tid, core id.
    set_current_thread(target_thread->tid, 0);

    // Check if it was setted correctly
    if ( lapic_info[0].current_tid < 0 || 
         lapic_info[0].current_tid >= THREAD_COUNT_MAX )
    {
        panic("__spawn_thread_by_tid_imp: lapic_info[0].current_tid\n");
    }

    IncrementDispatcherCount(SELECT_INITIALIZED_COUNT);


//
// Set the CPU core execution context to THREAD_CONTEXT.
//

    lapic_info[0].core_execution_context = THREAD_CONTEXT;


// local
// Set cr3 and flush TLB.
    //debug_print ("__spawn_thread_by_tid_imp: Load pml4\n");
    __spawn_load_pml4_table(target_thread->pml4_PA);

// #bugbug
// #todo: Maybe we need to call a method for that.
    // #bugbug: rever isso.
    asm ("movq %cr3, %rax");
    // #todo: wait here, (remember: we're using registers.)
    asm ("movq %rax, %cr3");


//
// iretq
//

    //debug_print("__spawn_thread_by_tid_imp: iretq\n");

// #todo
// Configurar a stackframe para saltar para
// qualquer ring.

// #todo
// Precisamos de uma flag que nos diga que estamos
// lançando uma thread durante uma interrupçao de timer (pit)
// para efetuarmos o 'EOI' propriamente.

    int eoi_is_needed = __spawn_is_eoi_needed();
    if (eoi_is_needed != TRUE){
        panic("__spawn_thread_by_tid_imp: eoi_is_needed != TRUE\n");
    }

//
// cpl
//


// Reinitialize the value for the previous CPL.
// It's similar what we de when we are gonna launch the thread 
// for the first time.

    target_thread->previous_cpl = target_thread->cpl;


// ===================
// ring 0

// #bugbug
// We're having problems when receiving syscalls from ring0.
// Our system interrupt is only for ring3 processes.
// Or when running a ring 0 thread the timer can fires 
// and lead us to this place.

    if (target_thread->cpl == RING0)
    {
        // #hack
        // target_thread->quantum = 100;

        // Here is the big moment, where we launch a ring 0 thread.
        // ring0 --> ring0 ?
        // No prob, this time!
        target_thread->transition_counter.to_supervisor++;
        __spawn_enter_kernelmode( 
            TRUE,  // EOI
            (unsigned long) target_thread->context.rip,
            (unsigned long) target_thread->context.rsp );

        goto fail;
    }

// ===================
// ring 1

    if (target_thread->cpl == RING1)
    {
        printk("__spawn_thread_by_tid_imp: RING1\n");
        goto fail;
    }

// ===================
// ring 2

    if (target_thread->cpl == RING2)
    {
        printk("__spawn_thread_by_tid_imp: RING2\n");
        goto fail;
    }

// ===================
// ring 3
    
    if (target_thread->cpl == RING3)
    {
        target_thread->transition_counter.to_user++;
        __spawn_enter_usermode( 
            TRUE,  // EOI
            (unsigned long) target_thread->context.rip,
            (unsigned long) target_thread->context.rsp );
        goto fail;
    }

fail:
    PROGRESS("__spawn_thread_by_tid_imp: iretq fail\n");
    panic   ("__spawn_thread_by_tid_imp: iretq fail\n");
}

// spawn_thread_by_tid:
// Wrapper: Interface to spawn a thread
void arch_spawn_thread_by_tid(tid_t tid)
{
    PROGRESS("arch_spawn_thread_by_tid:\n");

    if (tid < 0 || tid >= THREAD_COUNT_MAX)
    {
        printk("arch_spawn_thread_by_tid: TID=%d\n", tid);
        keDie();
    }
    __spawn_thread_by_tid_imp(tid);

// Not reached
    panic("arch_spawn_thread_by_tid:\n");
}

/*
// spawn_pid:
// Spawn the flower thread of a process.
// Remember we need to call this after 
// the irq0 interrupt. Cause the spawn routine
// has the eoi.
// #bugbug
// Not tested yet.
void spawn_pid(pid_t pid)
{
    struct te_d *p;
    tid_t __tid=-1;

// pid
    if (pid < 0 || pid >= PROCESS_COUNT_MAX ){
        panic("spawn_pid: pid\n");
    }

// process structure.
    p = (struct te_d *) teList[pid];
    if ((void*) p == NULL){
        panic("spawn_pid: p\n");
    }
    if ( p->used != TRUE || p->magic != 1234 ){
        panic("spawn_pid: p validation\n");
    }

// Spawn
    __tid = (tid_t) p->flower->tid;
    psSpawnThread(__tid);
// Not reached
    panic("spawn_pid: Fail\n");
}
*/

/*
void spawn_tid(int tid)
{
    struct thread_d *t;

    if (tid < 0 || tid >= THREAD_COUNT_MAX )
        panic("spawn_tid: tid\n");

    t = (struct thread_d *) threadList[tid];
    if ((void*) t == NULL)
        panic("spawn_tid: tid\n");
    if ( t->used != TRUE || t->magic != 1234 )
        panic("spawn_tid: validation\n");

// Spawn
    psSpawnThread(tid);
// Not reached
    panic("spawn_tid: Fail\n");
}
*/

