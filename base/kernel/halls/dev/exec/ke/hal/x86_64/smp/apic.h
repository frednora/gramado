// apic.h
// Advanced Programmable Interrupt Controller (APIC)
// + 82489DX
// + 82093AA for PIIX3-based systems
// Variants: xAPIC, x2APIC.
// 2015 - Created by Fred Nora.

// See:
// https://opensource.apple.com
// /source/xnu/xnu-2050.24.15/osfmk/i386/lapic.h.auto.html

// APICs (both local and I/O) are memory mapped devices. 
// The default location for the local APIC 
// is at 0xfee00000 in physical memory. 

#ifndef __SMP_APIC_H
#define __SMP_APIC_H    1


#define APIC_NULL  0

/*
LAPIC registers:
Software interacts with the local APIC by reading and writing its registers.
APIC registers are memory-mapped to a 4-KByte region of the 
processor’s physical address space with an initial 
starting address of FEE00000H. 
For correct APIC operation, this address space must be mapped to 
an area of memory that has been designated as strong uncacheable (UC).
(Credits: terenceli)
The default memory mapped address of the LAPIC 
is 0xFEE00000 but should be read from the MADT or MSRs. 
Each CPU has it's own LAPIC mapped at this location,
meaning CPUs cannot change each other's LAPICs.
(Credits: https://nemez.net/osdev/lapic.txt)
See:
losethos os - Adam1a.HPP.
// #todo: Vamos precisar de um endereço virtual para acessarmos isso.
*/

// BDA base address
#define BDA_BASE  0x040E
// MP signature. "_MP_".
#define MP_SIG  0x5F504D5F

// Base physical address
// 0xFEE00000
#define	APIC_DEFAULT_PHYS_BASE		__LAPIC_PA
#define LAPIC_BASE_PA    __LAPIC_PA

// Offsets:
#define LAPIC_APIC_ID                0x020
#define LAPIC_APIC_VERSION           0x030
#define LAPIC_TASK_PRIORITY          0x080
#define LAPIC_ARBITRATION_PRIORITY   0x090
#define LAPIC_PROCESSOR_PRIORITY     0x0A0
#define LAPIC_EOI                    0x0B0
#define LAPIC_LOG_DST                0x0D0
#define LAPIC_LDR                    0x0D0
#define LAPIC_DFR                    0x0E0
#define LAPIC_SVR                    0x0F0

#define LAPIC_ISR          0x100
#define LAPIC_TMR          0x180

#define LAPIC_IRR          0x200

#define LAPIC_ICR_LOW      0x300
#define LAPIC_ICR_HIGH     0x310

#define LAPIC_LVT_TIMER    0x320
#define LAPIC_LVT_THERMAL  0x330
#define LAPIC_LVT_PERF     0x340
#define LAPIC_LVT_LINT0    0x350
#define LAPIC_LVT_LINT1    0x360
#define LAPIC_LVT_ERR      0x370

#define LAPIC_INITIAL_COUNT_TIMER 	0x380
#define LAPIC_CURRENT_COUNT_TIMER	0x390
#define LAPIC_DIVIDE_TIMER		    0x3e0

// ====================

//
// ICR - Interrupt Command Register
//

// Delivery Mode
#define ICR_FIXED                       0x00000000
#define ICR_LOWEST                      0x00000100
#define ICR_SMI                         0x00000200
#define ICR_NMI                         0x00000400
#define ICR_INIT                        0x00000500
#define ICR_STARTUP                     0x00000600

// Destination Mode
#define ICR_PHYSICAL                    0x00000000
#define ICR_LOGICAL                     0x00000800

// Delivery Status
#define ICR_IDLE                        0x00000000
#define ICR_SEND_PENDING                0x00001000

// Level
#define ICR_DEASSERT                    0x00000000
#define ICR_ASSERT                      0x00004000

// Trigger Mode
#define ICR_EDGE                        0x00000000
#define ICR_LEVEL                       0x00008000

// Destination Shorthand
#define ICR_NO_SHORTHAND                0x00000000
#define ICR_SELF                        0x00040000
#define ICR_ALL_INCLUDING_SELF          0x00080000
#define ICR_ALL_EXCLUDING_SELF          0x000c0000


//
// Vectors
//

/*
// LAPIC Local Vector Table interrupt vectors
#define LVT_TIMER_VECTOR       0x20   // LAPIC timer interrupt
#define LVT_PERF_VECTOR        0x21   // Performance counter interrupt
#define LVT_LINT0_VECTOR       0x22   // Local interrupt line 0 (ExtINT)
#define LVT_LINT1_VECTOR       0x23   // Local interrupt line 1 (NMI)
#define LVT_ERROR_VECTOR       0x24   // LAPIC error interrupt
#define LVT_THERMAL_VECTOR     0x25   // Thermal sensor (if supported)
#define LVT_CMCI_VECTOR        0x26   // Corrected Machine Check (newer CPUs)

// LAPIC Spurious Interrupt Vector Register (SVR)
// Not part of the LVT; separate register at offset 0xF0.
// Bit 8 enables LAPIC, low byte defines spurious vector.
#define LAPIC_SPURIOUS_VECTOR  0xFF
*/


//
// Vectors
//

// 220–225
// (0xDC–0xE1) 

// LAPIC Local Vector Table interrupt vectors
#define LVT_TIMER_VECTOR       0xDC  //0x30   // LAPIC timer interrupt
#define LVT_PERF_VECTOR        0xDD  //0x31   // Performance counter interrupt
#define LVT_LINT0_VECTOR       0xDE  //0x32   // Local interrupt line 0 (ExtINT)
#define LVT_LINT1_VECTOR       0xDF  //0x33   // Local interrupt line 1 (NMI)
#define LVT_ERROR_VECTOR       0xE0  //0x34   // LAPIC error interrupt
#define LVT_THERMAL_VECTOR     0xE1  //0x35   // Thermal sensor (if supported)
#define LVT_CMCI_VECTOR        0xE2  //0x36   // Corrected Machine Check (newer CPUs)

// LAPIC Spurious Interrupt Vector Register (SVR)
// Not part of the LVT; separate register at offset 0xF0.
// Bit 8 enables LAPIC, low byte defines spurious vector.
#define LAPIC_SPURIOUS_VECTOR  0xFF


// ====================

//#define LAPICF_APIC_ENABLED		0x100


#define MPN_VECT		0x7F
#define MP_VECT_ADDR	(MPN_VECT*0x1000)

// msr
// Model specific registers.
#define IA32F_SCE	0x001
#define IA32F_LME	0x100
#define IA32_LAPIC_BASE	0x01B
#define IA32_EFER	0xC0000080
#define IA32_FS_BASE	0xC0000100
#define IA32_GS_BASE	0xC0000101


/*
typedef enum {
	ID			= 0x02,
	VERSION			= 0x03,
	TPR			= 0x08,
	APR			= 0x09,
	PPR			= 0x0A,
	EOI			= 0x0B,
	REMOTE_READ		= 0x0C,
	LDR			= 0x0D,
	DFR			= 0x0E,
	SVR			= 0x0F,
	ISR_BASE		= 0x10,
	TMR_BASE		= 0x18,
	IRR_BASE		= 0x20,
	ERROR_STATUS		= 0x28,
	LVT_CMCI		= 0x2F,
	ICR			= 0x30,
	ICRD			= 0x31,
	LVT_TIMER		= 0x32,
	LVT_THERMAL		= 0x33,
	LVT_PERFCNT		= 0x34,
	LVT_LINT0		= 0x35,
	LVT_LINT1		= 0x36,
	LVT_ERROR		= 0x37,
	TIMER_INITIAL_COUNT	= 0x38,
	TIMER_CURRENT_COUNT	= 0x39,
	TIMER_DIVIDE_CONFIG	= 0x3E,
} lapic_register_t;
 
See: apple opensource
*/

// #test
// Maybe we can have a state for the CPU,
// telling us if it is in a thread, in an interrupt or in the scheduler.
// Question?
// Is the thread currently executing its own code, or has its context already 
// been saved and the kernel is now free to manipulate it?
// #ps: 
// This field and that one t->context_saved are important in our mission 
// of keeping track of the ring 0 stack state.

// #todo
// Moment we need to set the field:
// 1. Dispatching a thread
// 2. Hardware interrupt entry
// 3. Entering the scheduler
// 4. Quantum expires
// 5. Switching to another thread
// 6. System call entry (future)
// 7. Nested IRQs (future)

typedef enum {

    INITIALIZATION_CONTEXT,  // The state if the CPU core is being initialized.

// The CPU is currently executing a thread's code.

    THREAD_CONTEXT,

// The CPU is currently executing the scheduler's code 
// with the thread's context saved.
// (zero gravity)

    SCHED_CONTEXT,

// The CPU is currently executing an interrupt handler's code.
// It describes how the CPU entered the kernel.

    HARDIRQ_CONTEXT,   // Context is fully saved
    SYSCALL_CONTEXT,   // Context is partially saved (dangerous) (int 0x80 ...)
    NMI_CONTEXT        // Context is fully saved

} core_execution_context_t;


// Initialization control.
// The base address by which each processor accesses its local APIC.
struct lapic_info_d
{
    int initialized;
	int running;  // Already initialized and running

	core_execution_context_t core_execution_context;

    unsigned long lapic_va;
    unsigned long lapic_pa; 
    int entry;  // pagedirectory entry. ?

    int local_id;  // CPU id? Provided by hardware.
    int local_version;

// #test: From apic timer configuration
// LAPIC counts consumed per millisecond.
    unsigned int apic_counts_per_ms;
	//unsigned int apic_timer_frequency_hz;

//
// Threads
//

// Current Interrupt Request Level for this processor.
// #ps:
// A thread’s scheduling priority and the processor’s current IRQL 
// determine whether a running thread can be pre-empted or interrupted. 

    int irql;

// This processor is responsable for scheduling?
	int is_scheduler;

// Is it in idle thread?
	int is_idle;

// The AP is been used as a dedicated service.
// If TRUE, It can be integrated into the scheduler for load balancing purpose.
    int dedicated_service;



// The idle thread for this processor:
// This thread will run here when there is no other job to do.
    tid_t idle_tid;   // TID
    pid_t idle_pid;   // PID

// The current thread running on this core.
// Currently having the processing time on this core.

	tid_t current_tid;  // TID
    pid_t current_pid;  // PID

//
// Head of READY threads
//

    struct thread_d *currentq;
    // int ready_count;

//
// Head of READY threads based on priority
//

    // Normal priorities
    struct thread_d  *p1q;  // Lower
    struct thread_d  *p2q;
    struct thread_d  *p3q;

    // System priorities
    struct thread_d  *p4q;
    struct thread_d  *p5q;
    struct thread_d  *p6q;  // Higher


//
// GDT support
//

// The base address for the gdt that belongs to this processor.
    unsigned long GDT_Base;
// The number of entries in this GDT.
	size_t GDT_NumberOfEntries;
// The table's size.
	size_t GDT_Size;


// Pointer for the tss that belongs to this processor.
	struct tss_d  *tss;

	// ...

	int gdt_initialized;
	int tss_initialized;
	// ...
};


// See: cpu.h
// One structure per processor
extern struct lapic_info_d lapic_info[NR_CPUS];

// The index for the BSP processor into the lapic_info[] table.
#define LAPIC_INFO_BSP_INDEX  0
// ...

// =======================

extern int apic_SPINLOCK;

unsigned int apic_get_id(int lapic_info_id);
unsigned int apic_get_id_00(void);

unsigned int apic_get_version(int lapic_info_id);
unsigned int apic_get_version_00(void);

void local_apic_eoi(int lapic_info_id);
void local_apic_eoi_00(void);

void apic_mark_cpu_as_running(int lapic_info_id);

// Handler for the lapic timer (test)
void apic_TimerHandler0000(void);

// Check presence of apic.
int has_apic (void);
void cpu_set_apic_base(unsigned long apic);
unsigned long cpu_get_apic_base(void); 

void local_apic_send_init(unsigned int apic_id, int lapic_info_id);
void local_apic_send_startup(unsigned int apic_id, unsigned int vector, int lapic_info_id);
void Send_INIT_IPI_Once(unsigned int apic_id, int lapic_info_id);
void Send_STARTUP_IPI_Twice(unsigned int apic_id, int lapic_info_id);
void Send_STARTUP_IPI_TwiceEx(unsigned int apic_id, int lapic_info_id, unsigned int vector);

void apic_setup_registers(int lapic_info_id);
int lapic_info_initializing(unsigned long lapic_pa, int lapic_info_id);

#endif    // __SMP_APIC_H

//
// End
//

