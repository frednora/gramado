// thread.h
// Created by Fred Nora.

#ifndef __INTAKE_THREAD_H
#define __INTAKE_THREAD_H    1


#define gramado_tid_t  tid_t

// --------------------------------
#define THREAD_MAGIC  1234  // In use
#define THREAD_STOCK  4321  // Free for reuse
//#define THREAD_MAGIC_ACTIVE    1234
//#define THREAD_MAGIC_REUSABLE  4321
//...

extern struct thread_d *LastReusableThread;

// =================================
// System threads: (canonical)
// The first system thread is '0'. It is the ring 3 init thread.
// The first user thread is '100'.
// We're gonna give less privilegies for those threads 
// equal and above 100. 


// --------------------------------

// Thresholds
#define SYSTEM_THRESHOLD_TID  0
#define USER_THRESHOLD_TID    100


// The first thread for the Init process
#define INIT_TID    SYSTEM_THRESHOLD_TID

// The source TID when kernel sends message to a thread
#define __HARDWARE_TID  (USER_THRESHOLD_TID - 1)


// Preemption support.
// Se pode ou não entrar em preempção. 
#define PREEMPTABLE    TRUE   // Yes
#define UNPREEMPTABLE  FALSE  // No

// Threads:
// Entre as janelas overlapped, a que estiver ativa,
// deve mudar o plano da thread para FOREGROUND.
#define BACKGROUND_THREAD  1 
#define FOREGROUND_THREAD  2

// Thread types
typedef enum {
    THREAD_TYPE_NULL,
    THREAD_TYPE_SYSTEM,  // High priority
    THREAD_TYPE_NORMAL   // Low priority
}thread_type_t;

typedef enum {
    THREAD_CLASS_NULL,
    THREAD_CLASS_CONSOLE,
    THREAD_CLASS_GUI
} thread_class_t;



typedef enum {

// General
// 1:: Safety. Null/default and lifecycle waits are checked before anything else.
    WAIT_REASON_NULL,           // Default / no reason (uninitialized)

// Lifecycle / Termination
// 1:: Safety. Null/default and lifecycle waits are checked before anything else.
    WAIT_REASON_WAIT4PID,       // Waiting for a child process to terminate
    WAIT_REASON_WAIT4TID,       // Waiting for a specific thread to terminate
    WAIT_REASON_PEXIT,          // Waiting for process to exit
    WAIT_REASON_TEXIT,          // Waiting for thread to exit

// Synchronization / Blocking
// 2:: Correctness. Synchronization ensures shared resources aren’t corrupted.

    WAIT_REASON_SEMAPHORE,      // Waiting on a semaphore
    WAIT_REASON_MUTEX,          // Waiting on a mutex/lock (mutual exclusion)
    WAIT_REASON_CONDITION,      // Waiting on a condition variable
    WAIT_REASON_RWLOCK,         // Waiting on a read/write lock
    WAIT_REASON_BLOCKED,        // Generic blocked state (unspecified resource)

// Scheduling / Preemption
// 3:: Performance. Scheduling/preemption decides CPU fairness.
    WAIT_REASON_YIELD,          // Voluntarily yielded CPU, waiting to be rescheduled
    WAIT_REASON_PREEMPTED,      // Preempted by a higher-priority thread
    WAIT_REASON_PRIORITY_BOOST, // Waiting for priority adjustment/boost

// I/O / External Events
// 4:: Responsiveness. I/O and messaging keep the system interactive.
    WAIT_REASON_IO,             // Waiting for I/O completion (disk, network, etc.)
    WAIT_REASON_TIMER,          // Sleeping until a timer/timeout expires
    WAIT_REASON_SIGNAL,         // Waiting for a signal/event
    WAIT_REASON_INTERRUPT,      // Waiting for a hardware interrupt

// System / Messaging
// 5:: Responsiveness. I/O and messaging keep the system interactive.
    WAIT_REASON_LOOP,           // Waiting for a system message (event loop)

// Debug / Development
// 6:: Diagnostics. Debugging reasons shouldn’t interfere with normal operation.
    WAIT_REASON_TEST,           // Developer test reason (custom use)
    WAIT_REASON_BREAKPOINT,     // Suspended at a debug breakpoint
    WAIT_REASON_TRACE           // Waiting for tracing/profiling event
} thread_wait_reason_t;


// #test: t->input_mode

// This thread does not want input
#define IM_NO_INPUT    0
// Do not process anything ...
// Just port the raw byte to the target thread.
#define IM_RAW_INPUT  1
// Kernel process the raw input
// and post the standard kernel input message.
#define IM_MESSAGE_INPUT  2


// #deprecated: Lets use input mode
// Input model
// #define INPUT_MODEL_NO_INPUT      0
//#define INPUT_MODEL_STDIN         1
//#define INPUT_MODEL_MESSAGEQUEUE  2


//
// Thread flags
//

// General system flags (t->flags)
#define TF_BLOCKED_SENDING      0x00000001  // Thread blocked trying to send
#define TF_BLOCKED_RECEIVING    0x00000002  // Thread blocked trying to receive
#define TF_TIMER                0x00000004  // Timer tick pending (coalesced)
#define TF_SIGNAL               0x00000008  // Process/thread signal pending
#define TF_RESOURCE_LOW         0x00000010  // Resource warning (memory/disk/network)
#define TF_SCHED_HINT           0x00000020  // Scheduler hint (priority boost/preemption)
#define TF_MODECHANGE           0x00000040  // System mode change (power/performance)
#define TF_INTERRUPT            0x00000080  // Hardware interrupt notification
#define TF_DEADLOCK             0x00000100  // Thread detected in deadlock cycle
#define TF_ALERTABLE            0x00000200  // Thread is in alertable wait state
#define TF_ALARM                0x00000400  // Alarm() syscall triggered
#define TF_PROFILE_EVENT        0x00000800  // Profiler tick/event pending
#define TF_EXIT_REQUEST         0x00001000  // Thread/process requested to exit
#define TF_WAKEUP               0x00002000  // Wakeup flag (sleep ended)
#define TF_DEBUG_BREAK          0x00004000  // Debug breakpoint hit
#define TF_TRACE_EVENT          0x00008000  // Tracing/profiling event
#define TF_INIT             0x00010000  // Marks this thread as the system’s bootstrap thread
#define TF_SYSTEM_THREAD    0x00020000  // Privileged system thread (kernel services, daemons)
#define TF_PREEMPTED        0x00040000  // Thread was preempted (quantum expired)
#define TF_YIELD            0x00080000  // Thread voluntarily yielded CPU
#define TF_SLEEP            0x00100000  // Thread entered sleep routine
#define TF_CALLBACK         0x00200000  // Callback in progress prevented context save
#define TF_FOREGROUND       0x00400000  // Thread is the current foreground thread
#define TF_BACKGROUND       0x00800000  // Thread is running in background plane
#define TF_IO_PENDING       0x01000000  // Thread has pending I/O completion
#define TF_PAGEFAULT        0x02000000  // Thread hit a page fault (pf_info_d updated)
#define TF_RESOURCE_GRANTED 0x04000000  // Resource allocation succeeded (memory, credits)
#define TF_RESOURCE_DENIED  0x08000000  // Resource allocation failed (out of quota)
#define TF_SUSPENDED        0x10000000  // Thread suspended by external request
#define TF_RESUMED          0x20000000  // Thread resumed after suspension
#define TF_TERMINATED       0x40000000  // Thread terminated (final cleanup pending)
#define TF_REUSE            0x80000000  // Thread marked for reuse (THREAD_STOCK)
// TF_DISPLAYSERVER_READY ?



// Input/UI flags (t->input_flags)
// Input flags for on‑the‑fly message synthesis
#define IFLAGS_MOUSEMOVE        0x00000001  // Cursor moved (coalesced)
#define IFLAGS_MOUSEWHEEL       0x00000002  // Wheel scrolled (delta stored until consumed)
#define IFLAGS_KEYSTATE         0x00000004  // Key pressed/released (queried as state)
#define IFLAGS_CHARREADY        0x00000008  // Character input available (after translation)
#define IFLAGS_PAINT            0x00000010  // Window marked dirty (synthesized WM_PAINT)
#define IFLAGS_RESIZE           0x00000020  // Window size changed (synthesized WM_SIZE)
#define IFLAGS_ACTIVATE         0x00000040  // Focus/activation change (synthesized WM_ACTIVATE)
#define IFLAGS_MOUSEHOVER       0x00000080  // Mouse hover/leave state
#define IFLAGS_MOUSEENTER       0x00000100  // Mouse entered window region
#define IFLAGS_MOUSELEAVE       0x00000200  // Mouse left window region
#define IFLAGS_INPUTLANGCHANGE  0x00000400  // Input language/layout changed
#define IFLAGS_CLIPBOARD_EVENT  0x00000800  // Clipboard content changed
#define IFLAGS_DRAGDROP         0x00001000  // Drag/drop operation pending
#define IFLAGS_TOUCH_EVENT      0x00002000  // Touch input detected
#define IFLAGS_GESTURE_EVENT    0x00004000  // Gesture (pinch/zoom/swipe) detected
#define IFLAGS_CARET_EVENT      0x00008000  // Caret moved/visibility changed
// ...



struct thread_transition_counter_d
{
    unsigned long to_supervisor;
    unsigned long to_user;
};


// Page fault information
struct pf_info_d
{
// This thread is in a PF interrupt routine
    int in_pf;
// Let's count the number of pf
    unsigned int pf_counter;
};

// --------------------------------

// Performance/Efficiency mode.
// PE_MODE_PERFORMANCE
// PE_MODE_EFFICIENCY
#define PE_MODE_PERFORMANCE  1000
#define PE_MODE_EFFICIENCY   2000

// --------------------------------

#define MSG_QUEUE_MAX  64

// #todo:
// Explain the prupose of this structure
struct deferred_d 
{

// == Sleep support ====
    int sleep_in_progress;
    int sleep_phase;
    unsigned long desired_sleep_ms;

// ---------------------------------
// Exit::
// We are waiting the right time to close a thread.
// The scheduler will do this job.
    int exit_in_progress;
    int exit_code;  // Reason to close the thread
};


// input_flags bit definitions
#define THREAD_WANTS_TAB   0x00000001  // Deliver TAB directly to thread
#define THREAD_WANTS_ESC   0x00000002  // Deliver ESC directly to thread
// ...

// Message Control structure
// Preferences when using the message system
struct msgctl_d 
{

// THREAD_WANTS_TAB | THREAD_WANTS_ESC ...
    unsigned long input_flags;

    int block_in_progress;
    int block_on_empty;
    // ...

// Counter for invalid or null messages
    int miss_count;

// Notifications
    int has_event_from_ds;
};

/*
Earth-bound States (Thread Creation and Termination)
INITIALIZED: Thread is created but not yet ready to run.
STANDBY: Thread is ready to be scheduled for execution.
ZOMBIE: Thread has finished executing but resources haven't been fully cleaned up.
DEAD: Thread has been completely terminated and resources released.

Space-bound States (Thread Execution)
READY: Thread is ready to run and is waiting for CPU time.
RUNNING: Thread is currently executing on a CPU.
WAITING: Thread is waiting for a specific condition or event to occur.
BLOCKED: Thread is waiting for an external resource (e.g., I/O) to become available.
*/

/*
Earth States (Lifecycle Management)
 + INITIALIZED (0) Context and parameters are created, but execution hasn’t started.
 + STANDBY (1) Prepared to run for the first time, but not yet scheduled.
 + ZOMBIE (2) Execution has terminated, but the thread object still exists (often used to collect exit status).
 + DEAD (3) Fully deleted; resources can be reclaimed.

Space States (Execution Flow)
 READY (4) Thread is ready to run again (waiting for CPU scheduling).
 RUNNING (5) Actively executing instructions on the CPU.
 WAITING (6) Suspended until some condition or resource becomes available.
 BLOCKED (7) Prevented from running due to an external event (e.g., I/O wait, synchronization).
*/

/*
Conceptual Difference
 + Earth group → Describes the existence and lifecycle of the thread object itself.
 + Space group → Describes the execution status of the thread while it exists.
*/

/*
 Thread states.
 Two groups:
 + Earth: (INITIALIZED, STANDBY, ZOMBIE, DEAD)
 + Space: (READY, RUNNING, WAITING, BLOCKED)
*/
typedef enum {

// The thread was create, but the structure is not 
// fully initialized yet.
    THREAD_STATE_CREATED,  // 0

// Earth states (lifecycle-related states)
    INITIALIZED,  // 1 - The context and parameters were created.
    STANDBY,      // 2 - Ready to run for the first time.
    ZOMBIE,       // 3 - Execution terminated.
    DEAD,         // 4 - Deleted. Now we can delete the object.

// Space states (execution-related states)
    READY,        // 5 - Thread is ready to run again.
    RUNNING,      // 6 - Thread is currently running. (This thread owns a CPU core)
    WAITING,      // 7 - Thread is waiting.
    BLOCKED,      // 8 - Thread is blocked by an event.

// The thread is not running. 
// The structure was not deleted, waiting for reuse.
    THREAD_STATE_WAITING_FOR_REUSE  // 9

} thread_state_t;

// The thread structure
struct thread_d 
{
    struct kobject_d kobj;
    int used;
    int magic;

// type:
// (SYSTEM, INTERACTIVE, BATCH)
// #todo: If the thread is not interactive,
// so it will not receive keyboard input.
    thread_type_t type;

    thread_class_t _class;

// The thread environment structure. (fka Process)
// The thread->te->pid ID is returned by getpid().
// It needs to be the same of tgid.
    struct te_d *te;

// Thread Group ID (thread environment id) (The PID)
// Shared among all threads in the same environment.
// This is the same value found in thread->te->pid.
// Returned by getpid().
    tgid_t tgid;

// Thread ID
// Unique per thread, used by the scheduler.
// Returned by gettid().
    tid_t tid;

// flags:
// TF_BLOCKED_SENDING - Blocked when trying to send.
// TF_BLOCKED_RECEIVING - Blocked when trying to receive.
// ...
    unsigned long flags;

    unsigned long input_flags;

// Used to share a cmdline between father and child.
    char cmdline[512]; 
    int has_cmdline;

// Priority support
    unsigned long base_priority;  // static 
    unsigned long priority;       // dynamic
// Can we boost the priority or not?
    int disable_boost;

// Quantum - Time slice
    unsigned long quantum_limit_min;
    unsigned long quantum_limit_max;
    unsigned long quantum;

// Input model
// Setup the input model for this thread ...
// So the kernel will know where are the places
// to send the input when this is the current thread.
// #todo:
// NOT_RECEIVING
    //unsigned long input_flags;

// #test
// #todo
// Do not process anything ...
// Just port the raw byte to the target thread.
// #define IM_RAW_INPUT    1
// Kernel process the raw input
// and post the standard input message.
// #define IM_MESSAGE_INPUT 2
    unsigned int input_mode;

// Delegate a second stdin reader for the foreground thread.
// Only the foreground thread can change this.
    tid_t stdin_second_reader_tid;

// Performance/Efficiency mode.
// PE_MODE_PERFORMANCE
// PE_MODE_EFFICIENCY
    unsigned int pe_mode;


// Surface
    struct rect_d *surface_rect;
// see: window.c
    struct WND_d *window;


// #important:
// We dont need to call only one handler for interupt.
// We can create a pluggable handler, where each thread
// can decide what handler it wants to call.
// Probably we can register it into the thread structure.

// ex: 
// Here we get the address for the handler 
// selected by this thread and call it.
    // t->sc80_handler ?

// See: x64sc.c

    // #todo: This is a work in progress
    //unsigned long sc80_handler;
    //unsigned long sc81_handler;
    //unsigned long sc82_handler;
    //unsigned long sc83_handler;


// #todo
// Other process can't take some actions on this thread
// if it is protected. 
// ex: It can't be killed by another process.

    int _protected;

// flag, Estado atual da tarefa. ( RUNNING, DEAD ... ).
    thread_state_t state;

// This is the first thread of a new clone process. (TID?)
    int new_clone;

// #todo
// Identifica uma thread como sendo uma thread que 
// pertence à um servidor. Então as threads desse tipo 
// ganham mais prioridade e mais tempo de processamento.

    // int isServerThread;

// #test
// Yield, Sleep, Exit ...
    struct deferred_d  Deferred;

// ---------------------------------
// Callback::
// During a callback, the thread can't have it's context saved.
// The callback state is a ghost context. If we save the context,
// it will overwrite the normal context.
// The callback is in progress
// The thread is following the path of: iret --> app --> restorer.
    int callback_in_progress;

// Handler (procedure)
// The app can install a handler anytime.
// Service 44000, simply install the handler.
// The ring 3 thread normally install a 
// ring 3 trampoline handler. The trampoline when called 
// will call the real callback handler.

    unsigned long cb_r3_address;

// The thread is in an alertable state
// The thread enter in the alertable state when it calls
// a message loop and wait for message for example.
    int is_alertable;

// ---------------------------------
// Signal::
    int signal_in_progress;

// #test:
    struct sigaction_d sigaction[32];

// #suspended (Maybe we dont need this anymore)
// #todo: We need the sinal handler. (r3 address)
    //unsigned long sig_handlers[32];  // installed via posix standard syscall.
    //unsigned long signal;
    //unsigned long umask;

// -------------

// #test
// Here we save an address for a system routine that will be called 
// by the kernel right before the thread goes to user mode.

    //unsigned long fn_system_routine;


// #test
// It is related with the moment where the task switching
// is in a state of zero gravity and it can do whatever it wants to do,
// because the state of the thread is fully saved and 
// and the next thread was not selected yet.

    int _its_my_party_and_ill_cry_if_i_want_to;

//
// Wait support
//

// The thread needs priority to respont to an event
    int has_pending_event;

// The thread is waiting for a reason
    thread_wait_reason_t wait_reason;

// Deadlock support
// Purpose: A flag (often 0 or 1) that indicates whether 
// this thread has been identified as part of a deadlock cycle.
    int deadlock_detected;

// #test
// Execution plane.
// The thread is is foreground or background.
// #ps: Actually we have a global variable that 
// says which thread is the foreground thread.
// This element looks kinda redundant.

    int plane;

//
// Names
//

// #todo
// We ned to work on that thing
// creating a canonical name for path.

    //char *name;  //@todo: Usar isso.
    unsigned long name_address;
    unsigned long name_pointer; 
    char short_name[4];
    char *cmd;  // path?
    
    // #test
    // estamos usando esse aqui.
    // Assim fica mais fácil enviar para o aplicativo.
    char __threadname[64];    // HOSTNAME_BUFFER_SIZE
    size_t threadName_len;    // len 

//
// == CPU =========================================
//

// What processor the thread is running now.
// See: lapic_info[] table.
    int current_processor;

// ?
// Processor affinity. (CPU pinning)
// The thread will execute only on the designated CPU(s).
// See: https://en.wikipedia.org/wiki/Processor_affinity
// Here it will represent an index into the lapic_info[] table.
// See: apic.h
    int affinity_processor[4];


// ORDEM: 
// O que segue é referenciado durante a interrupção de timer.

    //...

// ORDEM: 
// O que segue é referenciado durante o processo de task switch.

//
// == pml4 =======================================
//

// ------------------------------------
// PML4, PDPT0, PD0 table addresses for this thread.
// #todo: We can have a structure for these addresses.

// The PML4
    unsigned long pml4_VA;
    unsigned long pml4_PA;
// The first PDPT
    unsigned long pdpt0_VA;
    unsigned long pdpt0_PA;
// The first PD
    unsigned long pd0_VA;
    unsigned long pd0_PA;

// ------------------------------------

// Page Fault information
    struct pf_info_d  PF;

//
// CPL
//

// cpl: The thread was created with this CPL
    unsigned int cpl;

// previous cpl:
// The thread's CPL during the execption. Captured 
// from the stack frame.
// To remember whether the current kernel operation 
// originated from trusted kernel code or untrusted user code.
// More security checks when it comes from ring 3.
    unsigned int previous_cpl;

//
// IOPL in rflags
//

// The initial privilege level
    unsigned int rflags_initial_iopl;

// The current privilege level
    unsigned int rflags_current_iopl;


// The thread is running in the ring0 phase
// after the isr request.
//    int in_syscall;


// #remember: We compare this with the core's irql.
    int irql;

// Is preemptable or not.
    int is_preemptable;

// The thread was preempted.
// It can help the scheduler decide if the thread
// goes to the end of the queue or not.

    int preempted;


// ========================================================
// ORDEM: 
// O que segue é referenciado durante o processo de dispatch.

// #todo:
// We can have a struture for these values

// Heap and Stack
// #todo: Is it a virtual address?
    unsigned long HeapStart;
    unsigned long HeapSize;
    unsigned long StackStart;
    unsigned long StackSize;

// Service table?
// Endereço de um array contendo ponteiros para varios serviços
// que a thread pode usar.
    // unsigned long ServiceTable;

// ========================================================
// ORDEM: 
// Timer stuff

//
// == Time =============================
//

// ?
// Podemos criar a estrutura 'thread_time_d' t->time.step

// Transitions.
    struct thread_transition_counter_d  transition_counter;

// Quanto tempo passou, 
// mesmo quando a tarefa não esteve rodando.

    // unsigned long jiffies_alive;
    // unsigned long total_jiffies;

// step: 
// How many jiffies. 
// total_jiffies.
// Quantas vezes ela já rodou no total.
// Tempo total dado em jiffies.

// initial_jiffie: Spawn jiffie. Jiffie at spawn moment.
// ready_jiffie:   Time when the thred became ready.
// waiting_jiffie: Time when the thread started to wait.
// blocked_jiffie: Time when blocked.
// zombie_jiffie:  Time when the thread became a zombie.

// #todo:
// We can have a structure for these values

    unsigned long initial_jiffy;
    unsigned long ready_jiffy;
    unsigned long waiting_jiffy;
    unsigned long blocked_jiffy;
    unsigned long zombie_jiffy;

// Time when the thread needs to wakeup
    unsigned long wake_jiffy;

// How much jiffies until now
    unsigned long step;

// Quando ela foi criada.
// systime inicial da thread.
// Tempo total dado em milisegundos.

    unsigned long initial_time_ms;
    unsigned long total_time_ms; 

// Credits:
// O acumulo de creditos gera incremento de quantum.
    unsigned long credits;

    
// Quantos jiffies a thread ficou no estado e espera para
// pronta para rodar.
    unsigned long standbyCount;
    unsigned long standbyCount_ms;

// Quantos jiffies ela está rodando antes de parar.
    unsigned long runningCount;
    unsigned long runningCount_ms;


// It means a change in the quantum requested.
// In this case the dispatcher will change the quantum for this thread.
// This change will safelly cause the preemption of the thread.

    int _end_quantum_requested;

// obs: 
// ??
// A soma das 3 esperas é a soma do tempo de espera
// depois que ela rodou pela primeira vez.

//
// Contando o tempo nos estados de espera.
//

// Tempo de espera para retomar a execução.
// Limite esperando para rodar novamente.
// Talvez essa contagem nao precise agora. 
    unsigned long readyCount;
    unsigned long readyCount_ms;
    unsigned long ready_limit;

// Quantos jiffies esperando por algum evento.
// Quantos jiffies a thread pode esperar no maximo.
    unsigned long waitingCount; 
    unsigned long waitingCount_ms; 
    unsigned long waiting_limit;

// Quantos jiffies ficou bloqueada.
// Qauntos jiffies a thread pode esperar bloqueada.
    unsigned long blockedCount;
    unsigned long blockedCount_ms;
    unsigned long blocked_limit;

// How many times it was scheduled.
    unsigned long scheduledCount;

// Zombie ?


// #todo: 
// Deadline.
// Quando tempo a tarefa tem para que ela complete a sua execução.
// unsigned long DeadLine.
// unsigned long RemainingTime; 
// Ticks remaining. (Deadline)
// Contagem do prazo limite.
// Contagem regressiva.
// Isso eh usado por threads 'real-time'
    unsigned long ticks_remaining;

// Alarm
// Used by the alarm() standard syscall.
    unsigned long alarm;

//
// == Profiler ==================================
//

// #todo: Create a structure. (local, no pointer)
// Quanto por cento do tempo a thread ficou rodando.
// No caso do processo, é a soma do quanto ficou rodando 
// todas as suas threads.
// ? these names are not good.
    unsigned long profiler_percentage_running;
    unsigned long profiler_percentage_running_res;
    unsigned long profiler_percentage_running_mod;
    unsigned long profiler_ticks_running;
    unsigned long profiler_last_ticks;

// ORDEM: 
// O que segue é referenciado com pouca frequencia.

//lista de arquivos ??
//fluxo padrão. stdio, stdout, stderr
	//unsigned long iob[8];
    
//#bugbug: o vetor Stream[] conterá essas stream também.
//ponteiros para as streams do fluxo padrão.
//O processo tem streams ... Stream[] ...
//cada tread pode ter suas stream ... mesmo que herde streams 
//de processo ...
// ?? threads diferentes do mesmo processo podem atuar em streams 
// diferentes ??
	//unsigned long standard_streams[3];
	//unsigned long Streams[8];

//Obs: Cada processo está atuando em um diretório,
// mas será cada thread precisa atuar em um diretório diferente??
    //struct _iobuf *root;  // 4 root directory
    //struct _iobuf *pwd;   // 5 (print working directory) 
    //...

//
// link
//

// #test
// 'Group of two threads'.
// Copy when writing.
// + The purpose here is connecting two threads
// to post messages to two thread at the same time.
// + If the thread is linked to another thread,
// so, also post the same message to the linked thread.
// + It can produce a kind of echo for 'debuggers'.
// + Maybe some operations are only for connected threads.
// ex: When can change the priority oof both threads at the same time.
// >>> Se cada thread for encarada como se fosse um dispositivo serial,
//     entao faz sentido enviarmos mensagens pequenas entre elas.
//     Uma thread aduando como computador e outra como terminal.
    struct thread_d *link;
    int is_linked;

//
// Security
//

// #importante
// Isso é usado para gerência de memória e 
// para privilégios de acesso.

// usersession and cgroup
    struct usession_d *usession;  // user session
    struct cgroup_d *cg;          // cgroup

// #ORDEM:  
// O que segue é referenciado durante as trocas de mensagens.
// utilização de canais e IPC.

//
// LIS - Local Input State
//

// #important
// Here we have some elements to handle the input events
// in this thread.
// + We have a block for single shot event.
// + We have a block for a queue of events.
// + We have a set of variables to handle the flow.
// ...
// Keyboard input and window focus information:
// + Which window has keyboard focus?
// + Which window is active?
// + Which keys are considered pressed down?
// + The state of the caret.
// Mouse cursor management information
// + Which window has mouse capture?
// + The shape of the mouse cursor?
// + The visibility of the mouse cursor.
// ...
// #todo
// We don't need to have a window as an element in the event.
// We can include this window later when the app calls get_message().
// When the thread calls GetMessage(), 
// the keyboard event is removed from the queue and 
// assigned to the window that currently has input focus.
// #test
// Sending a message to the kernel.
// no queue.
// Flag avisando que tem nova mensagem.
// O kernel deve checar essa flag. Se ela estiver acionada,
// significa que o kernel deve processar essa mensagem.

//
// == Event queue ===========================================
//

// This is the event queue.
// It is used by the ring 3 processes.
// #todo: 
// We can put all these into a structure.
// Lists:
// window_list: pointer to window structure.
// msg_list:    event type.
// long1_list:  data 1
// long2_list:  data 2
// long3_list:  data 3
// long4_list:  data 4
// MAXEVENTS
// See: events.h

// ====================================================
// Message Queue
// For the msg_d structure,

//
// Message Queue (MQ)
//

// The message queue is used by the 'Message Broker' in broker/ipc/

    unsigned long MsgQueue[MSG_QUEUE_MAX];
    int MsgQueueHead;
    int MsgQueueTail;

    // #test
    // For mouse move optimization
    // Saving the position for the last input.
    //int MsgLastMessageIndex;

// Select the preferences when using the messages abouve.
    struct msgctl_d  msgctl;

// ====================================================

// #test
// Contador de mensagens enviadas.
// Também podemos contar alguns tipos de mensagens.

    //unsigned long post_message_counter;

// Waiting for a child:
// id do processo que a thread está esperando morrer.
    int wait4pid;
// id da thread que a thread está esperando morrer.
    int wait4tid;
    int wait4tid_pending;

//---------------------------------------

//
// Context
//

// #bugbug: This is only for x64 machines.
// see: x64cont.h
    struct x64_context_d  context;
// The context is already saved or not?
    // int saved;
    int context_saved;

// Para o kernel saltar para o novo processo.
    unsigned long ring0_rip;  //usado com o pd do kernel?
    unsigned long ripPA;
// O endereço incial, para controle.
    unsigned long initial_rip;

//
//  tss
//

// #todo
// isso é muito necessário.
// #todo: Create the structure.
    //struct x64tss_d *tss;

// Navigation
    struct thread_d *prev;
    struct thread_d *next;
};

// See: thread.c
extern struct thread_d  *InitThread;


// Maximum number of kernel threads in the system.
// Cada lista poderá usasr uma prioridadr diferente,
// um quantum diferente e talvez ter uma frequencia de timer diferente.
// All the threads
// see: thread.c

#define THREAD_COUNT_MAX  512  //1024 
//#define THREAD_COUNT_MAX  4096

// List of all threads.
// The master registry of all threads.
extern unsigned long threadList[THREAD_COUNT_MAX];

//
// == prototypes ===========================
//

// Create thread object
struct thread_d *threadObject(void);
struct thread_d *thread_alloc(void);

// From tlib.c
void show_slot(tid_t tid);
void show_slots(void);
void show_reg(tid_t tid);
void show_thread_information(void);


// From thread.c

int destroy_thread_structure(struct thread_d *thread);
int gc_thread_structure(struct thread_d *thread);

unsigned long GetThreadStats( tid_t tid, int index );

int get_thread_name(tid_t tid, char *buffer);
struct thread_d *find_ready_thread(void);

thread_state_t GetThreadState(struct thread_d *thread);
thread_type_t GetThreadType(struct thread_d *thread);



void SetCurrentTID(tid_t tid, int lapic_info_id);
tid_t GetCurrentTID(int lapic_info_id);


struct thread_d *get_thread_by_tid(tid_t tid);

void *GetCurrentThreadForThisCore(int lapic_id);
void *GetIdleThreadForThisCore(int lapic_id);

void *GetForegroundThread(void);
void *GetDSThread(void);

void 
set_thread_priority ( 
    struct thread_d *t, 
    unsigned long priority );
    
void threadi_power(
    struct thread_d *t, 
    unsigned long priority );

void release(tid_t tid);

void thread_select_for_execution(struct thread_d *Thread);

unsigned long 
thread_get_profiler_percentage (struct thread_d *thread);

void thread_show_profiler_info(void);
int thread_profiler(int service, int lapic_id);

int sys_notify_event(tid_t caller_tid, tid_t target_tid, int event_number);
int sys_msgctl(tid_t caller_tid, int option, int extra_value);

int 
link_two_threads( 
    struct thread_d *primary,
    struct thread_d *secondary );

int 
unlink_two_threads( 
    struct thread_d *primary,
    struct thread_d *secondary );

//
// Creation
//

struct thread_d *copy_thread_struct(struct thread_d *thread);

// =====

//
// Exit
//

int exit_thread(tid_t tid);
int exit_current_thread(void);

// ===

void 
SetThread_PML4PA ( 
    struct thread_d *thread, 
    unsigned long pa );

void check_for_dead_thread_collector (void);
void dead_thread_collector (void);

void kill_thread(tid_t tid);
void kill_all_threads(void);
void kill_zombie_threads(void);


//
// $
// CREATE THREAD
//

struct thread_d *create_thread ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl );

//
// $
// INITIALIZATION
//

int init_threads(void);

#endif    























