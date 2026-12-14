// x64.c
// see:
// https://wiki.osdev.org/CPUID

#include <kernel.h>

// See: hw1.asm
extern void DisableSSE(void);
extern void EnableSSE(void);

// 32 segment descriptors.
// see: x64gdt.h
struct segment_descriptor_d xxx_gdt[DESCRIPTOR_COUNT_MAX];
// Isso é o registro da gdt
struct gdt_ptr_d  xxx_gdt_ptr;


/*
 // 8259 isa irqs
unsigned char isa_irqs[16] = {
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F  
};
*/

static void __get_cpu_intel_parameters(void);

static int 
__x64_init_gdt_imp(
    int lapic_info_id, 
    unsigned long rin0_stack_base_address,
    struct segment_descriptor_d *gdt,
    struct gdt_ptr_d *gdtr );

//
// =====================================
//


void x64_load_cr8(unsigned long value)
{
    asm volatile ("movq %0, %%cr8"::"r"(value));
}


/*
; Setup systemcall64:
; Privilege transition: Moves execution from CPL=3 (user mode) to CPL=0 (kernel mode).
; Entry point: Loads RIP from the IA32_LSTAR MSR (Model Specific Register), 
; which must be set by the OS to point to the kernel’s syscall handler.
; Stack handling: The kernel is responsible for setting up a 
; separate stack for handling system calls, often using 
; the IA32_STAR MSR to define the stack segment.
; MSR setup: 
; The OS must configure IA32_STAR, IA32_LSTAR, and IA32_FMASK 
; before enabling SYSCALL/SYSRET.
; Shadow stacks (CET): On modern CPUs, SYSCALL also interacts 
; with shadow stack pointers (IA32_PL3_SSP MSR).

; RCX and R11 are handled automatically by the CPU 
; when you execute SYSCALL in long mode. 
; The hardware does the save/restore work as part 
; of the privilege transition.
; RCX: The CPU saves the user‑mode RIP (the return address) into RCX.
; R11: The CPU saves the user‑mode RFLAGS into R11.
;      Then it masks those flags using the 
;      IA32_FMASK MSR (to clear bits like interrupt enable).
;      On SYSRET, R11 is used to restore the original RFLAGS back to user mode.

; Flow summary:
; 1) User executes SYSCALL.
; 2) CPU:
; + Saves RIP → RCX.
; + Saves RFLAGS → R11.
; + Loads kernel RIP from IA32_LSTAR.
; + Loads CS/SS from IA32_STAR.
; + Applies IA32_FMASK to RFLAGS.
; 3) Kernel runs syscall handler.
; 4) Kernel eventually executes SYSRET.
; 5) CPU:
; + Restores RIP from RCX.
; + Restores RFLAGS from R11.
; + Returns to CPL=3.

*/

extern void systemcall64(void);  // entry point from assembly


// Segment selectors (from your GDT setup in x64.c)
#define KERNEL_CS  0x08
//#define KERNEL_SS 0x10
#define USER_CS    0x18  // Base address, without the extra bits.
//#define USER_SS  0x20  // Base address, without the extra bits.


// IA32_EFER  → enable SCE
// IA32_STAR  → which CS selectors to load
// IA32_LSTAR → the kernel entry point (systemcall64)
// IA32_FMASK → which flags to clear on entry

// Setup fast privilege transition user <--> kernel
void x64_setup_syscall64(unsigned long handler_address)
{
    unsigned int lo=0; 
    unsigned int hi=0;

    // 1. EFER:
    // Enable SYSCALL/SYSRET in EFER. (set SCE bit)
    cpuGetMSR(IA32_EFER, &lo, &hi);
    lo |= 1;
    cpuSetMSR(IA32_EFER, lo, hi);

    // 2. STAR: 
    // [63:48] = User CS (for sysret)
    // [47:32] = Kernel CS
    unsigned long star = ((unsigned long)USER_CS << 48) | ((unsigned long)KERNEL_CS << 32);
    cpuSetMSR(IA32_STAR, (unsigned int)star, (unsigned int)(star >> 32));

    // 3. LSTAR: 
    // entry point RIP for SYSCALL
    unsigned long lstar = (unsigned long) handler_address;
    cpuSetMSR(IA32_LSTAR, (unsigned int)lstar, (unsigned int)(lstar >> 32));

    // 4. FMASK: 
    // clear TF|DF|IF on entry
    unsigned long fmask = (1 << 8) | (1 << 9) | (1 << 10);
    cpuSetMSR(IA32_FMASK, (unsigned int)fmask, (unsigned int)(fmask >> 32));
}


// Local worker
// Helper to write the MSR
static inline void x64_write_gsbase(uint64_t value)
{
    unsigned int lo = (unsigned int)(value & 0xFFFFFFFF);
    unsigned int hi = (unsigned int)(value >> 32);
    cpuSetMSR(IA32_KERNEL_GS_BASE, lo, hi);
    // Optional: also set the active one if you want
    // cpuSetMSR(IA32_GS_BASE, lo, hi);
}


// Setup the GS base for a given core
// Call this once for every core (BSP + APs)
// When this is called:
// + in x64smp.c for BSP
// + in apmain.c for AP
void x64_setup_cpu_local(int cpu_id)
{
    if (cpu_id < 0 || cpu_id >= NR_CPUS)
        panic("x64_setup_cpu_local: invalid cpu_id");

//
// Fill the structure
//

    // id
    cpu_locals[cpu_id].cpu_id = (uint32_t) cpu_id;

    // Optional: store a pointer to your existing structure
    // cpu_locals[cpu_id].lapic = &lapic_info[cpu_id];

    // ...

    // Point KERNEL_GS_BASE to this core's structure
    x64_write_gsbase(
        (uint64_t) &cpu_locals[cpu_id]
    );
}

// #ps: used for debug
void x64_show_cpu_locals_table(void)
{
    int i;

    //for (i=0; i<NR_CPUS; i++)
    for (i=0; i<5; i++)
    {
        printk("cpu id: %d\n", cpu_locals[i].cpu_id);
    }
}


//
// =====================================
//

// Set segment.
// Probably stolen from minix or netbsd.
// See: x64gdt.h

void
set_gdt_entry ( 
    struct segment_descriptor_d *sd, 
    unsigned int limit,
    unsigned int base,
    unsigned char type,
    unsigned char s, 
    unsigned char dpl, 
    unsigned char p, 
    unsigned char avl,
    unsigned char l,
    unsigned char db,   //Sz 
    unsigned char g )
{
    if ( (void*) sd == NULL ){
        debug_print ("[x64] set_gdt_entry: sd\n");
        panic       ("[x64] set_gdt_entry: sd\n");
    }

// limit
    sd->limit_15_0  = (limit & 0xFFFF);       // (16) segment extent (lsw) 
    sd->limit_19_16 = ((limit >> 16) & 0xF);  // (4)

// base
    sd->base_15_0   = (base & 0xFFFF);         // (16) lsw
    sd->base_23_16  = ((base >> 16) & 0xFF);   // (8)
    sd->base_31_24  = ((base  >> 24) & 0xFF);  // (8)

// access byte
    sd->type  = ( type & 0xF );  // (4)
    sd->s     = ( s    & 0x1 );  // (1)
    sd->dpl   = ( dpl  & 0x3 );  // (2)
    sd->p     = ( p    & 0x1 );  // (1)

//
    sd->avl  = (avl & 1);  // (1)  
    sd->l    = (l   & 1);  // (1)
    sd->db   = (db  & 1);  // (1)
    sd->g    = (g   & 1);  // (1)
}

// # not tested yet
void x64_load_ltr(int tr)
{
    asm volatile ( \
        " movw %w0, %%ax \n \
          ltrw %%ax \n    "\
        :: "a"(tr) );
}



/*
 * __x64_init_gdt_imp:
 *     It creates a TSS and sets up some entries in the GDT.
 *     See: x86gdt.h
 */

// See: x86_64.asm
extern void asm_load_gdt(unsigned long gdtr_address);


// Initialize GDT for a given processor
// IN: 
// + index for lapic_info[i] table
// + ring 0 stack base for the TSS that belongs to this core

// #bugbug
// Here we are using a defined GDT address valid only for the BSP core.
// If the other cores want to use this function it needs to provide
// the address for the gdt via parameter.

static int 
__x64_init_gdt_imp(
    int lapic_info_id, 
    unsigned long rin0_stack_base_address,
    struct segment_descriptor_d *gdt,
    struct gdt_ptr_d *gdtr )
{

// #todo:
// Each processor needs to have its own GDT and TSS.
// We can include then inside the lapic_info structure.

    struct tss_d  *tss;

    // debug_print ("[x64] __x64_init_gdt_imp: [DANGER] \n");

    if ((void *) gdt == NULL){
        panic("__x64_init_gdt_imp: gdt\n");
    }
    if ((void *) gdtr == NULL){
        panic("__x64_init_gdt_imp: gdtr\n");
    }

// Clean the GDT. #danger
// 32 segment descriptors.
// see: x64gdt.h

    if (lapic_info_id < 0)
        panic("__x64_init_gdt_imp: lapic_info_id\n");
    if (lapic_info_id >= NR_CPUS)
        panic("__x64_init_gdt_imp: lapic_info_id\n");

//
// The base address for the GDT
//

    // This is the pointer for an array os structures.
    // This is the GDT with 32 entries.

    lapic_info[lapic_info_id].GDT_Base = (unsigned long) &gdt[GNULL_SEL];
    unsigned long BaseAddress = lapic_info[lapic_info_id].GDT_Base;

//
// The number of entries. (32)
//

    //size_t GDT_NumberOfEntries = DESCRIPTOR_COUNT_MAX;  //32 
    lapic_info[lapic_info_id].GDT_NumberOfEntries = DESCRIPTOR_COUNT_MAX;  //32 
    size_t NumberOfEntries = lapic_info[lapic_info_id].GDT_NumberOfEntries;

//
// The size
//

    //size_t GDT_Size = 
    //    (size_t) ( sizeof(struct segment_descriptor_d) * GDT_NumberOfEntries );
    lapic_info[lapic_info_id].GDT_Size = 
        (size_t) ( NumberOfEntries * sizeof(struct segment_descriptor_d) );
    size_t gdt_size = lapic_info[lapic_info_id].GDT_Size;


//
// Clear the table
//

    memset ( BaseAddress, 0, gdt_size );


// ---------------------------
// Segment Descriptor

// IN: 
// (entry address, limit, base, type, s, dpl, p, avl, l, db, g)


// ----------------
// null
// GNULL_SEL      0  // Null descriptor
// Create the NULL entry.

    set_gdt_entry ( 
        &gdt[GNULL_SEL], 
        0,0,0,0,0,0,0,0,0,0 );

// ----------------
// GCODE_SEL      1  // Kernel code descriptor
// GDATA_SEL      2  // Kernel data descriptor
// ring 0
// dpl 0
// (n, limit, base, type, s, dpl, p, avl, l, db, g)

// k code
// For long mode code: 
// Kernel code (selector 0x08) L=1, DB=0, G=1
    set_gdt_entry ( 
        &gdt[GCODE_SEL], 
        0,    // limit
        0x0,  // base
        SEG_CODE_EXRD, // type = 0xA (Execute/Read)
        1,    // s (S = 1 → Code/Data segment) | S = 0 → System segment
        DPL_RING0,  // dpl=0
        1,    // p
        0,    // avl
        1,    // L = 1 → 64‑bit code segment.
        0,    // DB = 0 → ignored when L=1.
        1     // G = 1 → granularity (limit scaled in 4KB).
        );   

// k data
// For long mode data:
// Kernel data (selector 0x10) L=0, DB=1, G=1
    set_gdt_entry ( 
        &gdt[GDATA_SEL], 
        0,    // limit
        0x0,  // base
        SEG_DATA_RDWR, // type = 0x2 (Read/Write)
        1,    // s (S = 1 → Code/Data segment) | S = 0 → System segment
        DPL_RING0,  // dpl=0
        1,    // p
        0,    // avl
        0,    // L = 0 → must be 0 for data segments.
        1,    // DB = 1 → required for data segments in long mode.
        1     // G = 1 → granularity (limit scaled in 4KB).
        );   

// ----------------
// GUCODE_SEL     3  // User code descriptor
// GUDATA_SEL     4  // User data descriptor
// ring 3
// dpl 3
// (n, limit, base, type, s, dpl, p, avl, l, db, g)

// u code
// For long mode code: 
// User code (selector 0x) L=1, DB=0, G=1
    set_gdt_entry ( 
        &gdt[GUCODE_SEL], 
        0,    // limit
        0x0,  // base
        SEG_CODE_EXRD, // type=0xA (Execute/Read)
        1,    // s
        DPL_RING3,  // dpl=3
        1,    // p
        0,    // avl
        1,    // l
        0,    // db
        1     // g
    );

// u data
// For long mode data:
// User data (selector 0x) L=0, DB=1, G=1

    set_gdt_entry ( 
        &gdt[GUDATA_SEL], 
        0,      // limit   
        0x0,    // base
        SEG_DATA_RDWR, // type=0x2 (Read/Write)
        1,      // s
        DPL_RING3,  // dpl=3
        1,      // p
        0,      // avl
        0,      // l
        1,      // db
        1       // g
    );

// ----------------

//
// tss
//

// Creating a TSS and initializing it.
// Save current tss.
// Create gdt entry for the tss. (two entries)

    //tss = (void *) kmalloc( sizeof(struct tss_d) );
    tss = (struct tss_d *) &TSS[lapic_info_id];   // For a target cpu id

    if ((void *) tss == NULL)
    {
        debug_print("__x64_init_gdt_imp:\n");
              panic("__x64_init_gdt_imp:\n");
    }
    //memset( tss, 0, sizeof(struct tss_d) );
    memset(&TSS[lapic_info_id], 0, sizeof(struct tss_d));


// Initializing the tss structure,
// given the ring0 stack pointer.
// IN:
// + TSS pointer
// + Ring 0 stack address for this processor

    tss_init ( 
        (struct tss_d *) tss,
        (void *) rin0_stack_base_address 
    );

// System Segment Descriptor

// GTSS_SEL       5  // tss
// GTSS_CONT_SEL  6  // tss continuação
// tss, dpl 3
// Two entries.

    // tss
    set_gdt_entry( 
        &gdt[GTSS_SEL], 
        sizeof(struct tss_d) - 1,   // limit
        (unsigned long) tss,    // base 
        0x9,  // type = (64-bit TSS (Available))
        0,    // S = 0 → system descriptor (not code/data)
        DPL_RING0,  // DPL = ring 0
        1,   // p
        0,   // avl
        0,   // l
        0,   // db
        1    // g
    );

    // tss cont.
    set_gdt_entry( 
        &gdt[GTSS_CONT_SEL], 
        (unsigned long) tss >> 32,
        (unsigned long) tss >> 48,
        0,0,0,0,0,0,0,0);


//
// Save the tss pointer into the lapic_info structure.
//

    //lapic_info[lapic_info_id].tss = (struct tss_d *) tss;
    lapic_info[lapic_info_id].tss = (struct tss_d *) &TSS[lapic_info_id];


//
// Load GDT
//

// ------------------
// Register the GDT using assembly.
// Limit and base.
// See: x86_64.asm
// See: x64gdt.h

/*
    xxx_gdt_ptr.limit = 
        (unsigned short) ((DESCRIPTOR_COUNT_MAX * sizeof(struct segment_descriptor_d) ) -1);
    xxx_gdt_ptr.base = 
        (unsigned long) &xxx_gdt[GNULL_SEL];
    asm_load_gdt( (unsigned long) &xxx_gdt_ptr );
    //load_gdt (&xxx_gdt_ptr);
*/

    gdtr->limit =
        (unsigned short) ((DESCRIPTOR_COUNT_MAX * sizeof(struct segment_descriptor_d)) - 1);
    gdtr->base =
        (unsigned long) &gdt[GNULL_SEL];

    asm_load_gdt((unsigned long) gdtr);
    //load_gdt (gdtr);

// ------------------

//
// Load TR
//

    // 0x2B = (0x28+3).
    //x64_load_ltr(0x2B);  // Ring 3 DPL
    x64_load_ltr(0x28);   // Ring 0 DPL

// #todo
// print gdt entries.

    lapic_info[lapic_info_id].gdt_initialized = TRUE;
    lapic_info[lapic_info_id].tss_initialized = TRUE;
    // ...

    return 0;
}

/*
 * x64_init_bsp_gdt:
 *     // Setup GDT and TSS for the BSP core
 *     It creates a TSS and sets up some entries in the GDT.
 *     Called by hal.c
 *     See: x86gdt.h
 */

int x64_init_bsp_gdt(unsigned long rin0_stack_base_address)
{
    static int LAPIC_INFO_ID = 0;  // Index in lapic_info[] table

    // #breakpoint
    // x_panic("x64_init_bsp_gdt: breakpoint");

    // worker
    __x64_init_gdt_imp(
        LAPIC_INFO_ID,              // core id
        rin0_stack_base_address,    // stack address for the TSS 
        xxx_gdt,                    // gdt
        &xxx_gdt_ptr                // gdtr
    );

    return 0;
}

// Setup GDT and TSS for the AP core
int 
x64_init_ap_gdt(
    int lapic_info_id, 
    unsigned long rin0_stack_base_address,
    struct segment_descriptor_d *gdt,
    struct gdt_ptr_d *gdtr )
{

    // #breakpoint
    // x_panic("x64_init_ap_gdt: breakpoint");

    if ((void *) gdt == NULL){
        panic("x64_init_ap_gdt: gdt\n");
    }
    if ((void *) gdtr == NULL){
        panic("x64_init_ap_gdt: gdtr\n");
    }

    // worker
    __x64_init_gdt_imp(
        lapic_info_id,              // core id
        rin0_stack_base_address,    // stack address for the TSS 
        gdt,                        // gdt
        gdtr                        // gdtr
    );

    return 0;
}



// ==========================

/*
 * __get_cpu_intel_parameters:
 *     Pega os parâmetros da cpu x64 através da instrução cpuid.
 * Vendor               = 0.
 * Apic ??              = 1.
 * Number of cores      = 4.
 * Name                 = 0x80000002,0x80000003,0x80000004. (Processor Brand String).
 * Max feature id       = 0x80000000.
 * L2 cache information = 0x80000006.(Extended L2 Cache Features)
 * core per die         = 0x80000008.
 */
// #todo:
// apic
// The CPUID.01h:EDX[bit 9] flag 
// specifies whether a CPU has a built-in local APIC. 
// According to the Intel CPUID application note, 
// we should first check the Vendor ID String for "GenuineIntel" 
// before taking out information, such as 
// the Processor Signature, Processor Feature Flags, etc. 

static void __get_cpu_intel_parameters(void)
{
    // #todo: Can I use 'unsigned int'?
    unsigned long eax=0;
    unsigned long ebx=0;
    unsigned long ecx=0;
    unsigned long edx=0;
    unsigned long buffer[8];
    int MASK_LSB_8 = 0xFF;

    //debug_print ("__get_cpu_intel_parameters: [FIXME]\n");

//========================================
// EAX=0: Highest Function Parameter and Manufacturer ID
// #todo: eax
// eax = Maximum meaningful value for the InfoType parameter. 
// Vendor.
// ebx = Identification String (part 1)
// ecx = Identification String (part 3)
// edx = Identification String (part 2)

    cpuid ( 0, eax, ebx, ecx, edx ); 
    buffer[0] = ebx;
    buffer[1] = edx;
    buffer[2] = ecx;
    buffer[3] = 0;

    processor->Vendor[0] = ebx;
    processor->Vendor[1] = edx;
    processor->Vendor[2] = ecx;
    processor->Vendor[3] = 0;

    hal_set_machine_type(Processor_NULL);

// Intel?
// #todo: definir Intel como 1.
    if ( ebx == CPUID_VENDOR_INTEL_1 && 
         edx == CPUID_VENDOR_INTEL_2 && 
         ecx == CPUID_VENDOR_INTEL_3 )
    {
        hal_set_machine_type(Processor_INTEL);
        g_processor_count = 1;
    }

//========================================
// EAX=1: Processor Info and Feature Bits

//
// Output para argumento 1. 
//

// eax:
//  0- 3 Stepping ID
//  4- 7 Model
//  8-11 Family
// 12-13 Processor Type
// 14-15 Reserved
// 16-19 Extended model
// 20-27 Extended family
// 28-31 Reserved

// ebx:
//  0- 7 Brand Index
//  8-15 CLFLUSH cache line size / 8.
// 16-23 Reserved
// 24-31 APIC Physical ID.

// ecx:
//     0 SSE3 New Instructions
// 1 PCLMUL 
// 2 DTES64
//     3 MONITOR/MWAIT
//     4 CPL Qualified Debug Store
// 5 - VMX support
// 6 - SMX
// 7 - EST
// 8 Thermal Monitor 2
// 9 SSSE3
// 10 L1 Context ID
// 11-31 Reserved

// edx: 
//  0 FPU x87 FPU on Chip.
//  1 VME Virtual-8086 Mode Enhancement
//  2 DE Debugging Extensions
//  3 PSE Page Size Extensions
//  4 TSC Time Stamp Counter
//  5 MSR RDMSR and WRMSR Support.
//  6 PAE Physical Address Extensions
//  7 MCE Machine Check Exception
//  8 CX8 CMPXCHG8B Inst.
//  9 APIC APIC on Chip.
// 10 n/a Reserved
// 11 SEP SYSENTER and SYSEXIT
// 12 MTRR Memory Type Range Registers
// 13 PGE PTE Global Bit
// 14 MCA Machine Check Architecture
// 15 CMOV Conditional Move/Compare Instruction
// 16 PAT Page Attribute Table
// 17 PSE Page Size Extension (PSE36)
// 18 PSN Processor Serial Number
// 19 CLFSH CFLUSH Instruction
// 20 n/a Reserved
// 21 DS Debug Store
// 22 ACPI Thermal Monitor and Clock Ctrl
// 23 MMX MMX Technology
// 24 FXSR FXSAVE/FXRSTOR
// 25 SSE SSE Extensions
// 26 SSE2 SSE2 Extensions
// 27 SS Self Snoop
// 28 HTT Hyper-threading technology.
// 29 TM Thermal Monitor
// 30 n/a Reserved
// 31 PBE Pend. Brk. En.

    cpuid ( 1, eax, ebx, ecx, edx );

// eax:
// Processor Version Information 
    processor->Stepping_ID = 
        (unsigned long)( eax        & 0xF);  //stepping
    processor->Model = 
        (unsigned long)((eax >> 4)  & 0xf);  //model
    processor->Family_ID = 
        (unsigned long)((eax >> 8)  & 0xf);  //family
    processor->Processor_Type = 
        (unsigned long)((eax >> 12) & 0x3);  //processor type
    processor->Extended_Model_ID = 
        (unsigned long)((eax >> 16) & 0xf);  //extended model
    processor->Extended_Family_ID = 
        (unsigned long)((eax >> 20) & 0xff); //extended family
    // 31 ~ 28 Reserved??

// ebx:
// Additional Information 

    //processor->xx = (unsigned long)((ebx >> 9) & 0x0001);
    //... 

// ecx e edx:
// Feature Information 

// ecx

// SSE3 - bit 0.
    processor->hasSSE3 = 
        (unsigned long)(ecx & 0x0001);

// bit 5. 
// In Intel CPUs, bit 5 of ECX (when EAX=1) indicates 
// whether VMX (Intel VT-x) is supported.
// Intel (VMX)	EAX=1	ECX[5]	1 = VMX supported
    processor->hasVMX = 
        (unsigned long)((ecx >> 5) & 0x0001);

// edx:

// The CPUID.01h:EDX[bit 0] flag.
// Specifies whether a CPU has a built-in local x87 FPU. 
    processor->hasX87FPU = 
        (unsigned long)(edx & 0x0001);

// PSE - bit 3.
    processor->hasPSE = 
        (unsigned long)((edx >> 3) & 0x0001);

// TSC - bit 4.
    processor->hasTSC = 
        (unsigned long)((edx >> 4) & 0x0001);

//The presence of MSRs on your processor is 
//indicated by CPUID.01h:EDX[bit 5].
    processor->hasMSR = 
        (unsigned long)((edx >> 5) & 0x0001);

// PAE - bit 6.
    processor->hasPAE = 
        (unsigned long)((edx >> 6) & 0x0001);

// The CPUID.01h:EDX[bit 9] flag 
// Specifies whether a CPU has a built-in local APIC. 
    processor->hasAPIC = 
        (unsigned long)((edx >> 9) & 0x0001);

// MTRR Memory Type Range Registers
    processor->hasMTRR = 
        (unsigned long)((edx >> 12) & 0x0001);

// PAT - Page Attribute Table
    processor->hasPAT = 
        (unsigned long)((edx >> 16) & 0x0001);

// PSE - Page Size Extension (PSE36)
    processor->hasPSE36 = 
        (unsigned long)((edx >> 17) & 0x0001);

// PSN - Processor Serial Number
    processor->hasPSN = 
        (unsigned long)((edx >> 18) & 0x0001);

//---

// MMX
    processor->hasMMX = 
        (unsigned long)((edx >> 23) & 0x0001);

// SSE
    processor->hasSSE = 
        (unsigned long)((edx >> 25) & 0x0001);

// SSE2
    processor->hasSSE2 = 
        (unsigned long)((edx >> 26) & 0x0001);

// HTT - hyper-threading technology
    processor->hasHTT = 
        (unsigned long)((edx >> 28) & 0x0001);

    // ...

//========================================
// EAX=2: Cache and TLB Descriptor information

    // ...

//========================================
// EAX=3: Processor Serial Number

//Serial number ???
    //cpuid( 3, eax, ebx, ecx, edx );

//========================================
// EAX=4 and EAX=Bh: Intel thread/core and cache topology

//Check number of cores.
    //cpuid( 4, eax, ebx, ecx, edx );

//========================================
    // EAX=6: Thermal and power management

//========================================
    // EAX=7, ECX=0: Extended Features
    // EAX=7, ECX=1: Extended Features

// ============================================
// hv
// See: hv.h

// hypervisor vendor identification
// hypervisor level 4000_0000h
    cpuid(HV_CPUID_IDENTIFICATION, eax, ebx, ecx, edx);
    processor->hvName[0] = ebx;
    processor->hvName[1] = ecx;
    processor->hvName[2] = edx;
    processor->hvName[3] = 0;

// #todo
// Some hypervisor provides more information in 0x40000001 and 0x40000002.


//========================================
// EAX=80000000h: Get Highest Extended Function Implemented
// Max feature id.

    cpuid(0x80000000, eax, ebx, ecx, edx);
    buffer[0] = eax;  //Maximum meaningful value of InfoType for extended function CPUID information.
    buffer[1] = ebx;  //reserved
    buffer[2] = ecx;  //reserved
    buffer[3] = edx;  //reserved
    buffer[4] = 0; 
    processor->MaxFeatureId = (unsigned long)(eax & MASK_LSB_8);
    //printk("Max feature id ={%d}\n", (unsigned long) processor->MaxFeatureId);

//========================================
// EAX=80000001h: Extended Processor Info and Feature Bits

    cpuid ( 0x80000001, eax, ebx, ecx, edx);
    buffer[0] = eax;  //Processor Brand String
    buffer[1] = ebx;  //Processor Brand String
    buffer[2] = ecx;  //Processor Brand String
    buffer[3] = edx;  //Processor Brand String
    buffer[4] = 0;

// AMD (SVM)	EAX=0x80000001	ECX[2]	1 = SVM supported
    processor->hasSVM = 
        (unsigned long)((ecx >> 2) & 0x0001);

//========================================
// EAX=80000002h, 80000003h, 80000004h: 
// Processor Brand String

/*name part 1*/
    cpuid ( 0x80000002, eax, ebx, ecx, edx);
    buffer[0] = eax;  //Processor Brand String
    buffer[1] = ebx;  //Processor Brand String
    buffer[2] = ecx;  //Processor Brand String
    buffer[3] = edx;  //Processor Brand String
    buffer[4] = 0;
    //salva na estrutura.
    processor->BrandName[0] = eax;
    processor->BrandName[1] = ebx;
    processor->BrandName[2] = ecx;
    processor->BrandName[3] = edx;
    //printk("CPU={%s", &buffer[0]);
    //printk("%s",&buffer[0]);

/*name part 2*/
    cpuid ( 0x80000003, eax, ebx, ecx, edx);
    buffer[0] = eax;  //Processor Brand String, continued
    buffer[1] = ebx;  //Processor Brand String, continued
    buffer[2] = ecx;  //Processor Brand String, continued
    buffer[3] = edx;  //Processor Brand String, continued
    buffer[4] = 0;
    //salva na estrutura.
    processor->BrandName[4] = eax;
    processor->BrandName[5] = ebx;
    processor->BrandName[6] = ecx;
    processor->BrandName[7] = edx;
    //printk("%s",&buffer[0]);

/*name part 3*/
    cpuid ( 0x80000004, eax, ebx, ecx, edx);
    buffer[0] = eax; //Processor Brand String, continued
    buffer[1] = ebx; //Processor Brand String, continued
    buffer[2] = ecx; //Processor Brand String, continued
    buffer[3] = edx; //Processor Brand String, continued
    buffer[4] = 0;
    // Salva na estrutura.
    processor->BrandName[8]  = eax;
    processor->BrandName[9]  = ebx;
    processor->BrandName[10] = ecx;
    processor->BrandName[11] = edx;
    //printk("%s}\n",&buffer[0]);

//========================================
// EAX=80000005h: L1 Cache and TLB Identifiers

//========================================
// EAX=80000006h: Extended L2 Cache Features

// Pegamos logo acima.
    if (processor->MaxFeatureId < 6)
    {
        debug_print("__get_cpu_intel_parameters: Cache Extended Feature not supported\n");
        //printk("Cache Extended Feature not supported\n");
        //goto done;
        return;  // Why?
    }

/*
 * L2 cache information (Intel)
 * EAX Reserved
 * EBX Reserved
 * ECX Bits:
 *     Bits 0-7: Cache Line Size.
 *     Bits 12-15: L2 Associativity.
 *     Bits 16-31: Cache size in 1K units.
 * EDX Reserved
 */

    cpuid ( 0x80000006, eax, ebx, ecx, edx );
    buffer[0] = eax;
    buffer[1] = ebx;
    buffer[2] = ecx;
    buffer[3] = edx;
    buffer[4] = 0;

// Bits 0-7: Cache Line Size.
    processor->L2LineSize = 
        (unsigned long)(ecx & 0x00FF);

// Bits 12-15: L2 Associativity.
    processor->L2Associativity = 
        (unsigned long)((ecx >> 12) & 0x000F);

// Bits 16-31: Cache size in 1K units.
    processor->L2Cachesize = 
        (unsigned long)((ecx >> 16) & 0xFFFF);

    //printk("L2LineSize={%d Byte}\n",(unsigned long) processor->L2LineSize);
    //printk("L2Cachesize={%d KB} \n",(unsigned long) processor->L2Cachesize);

//========================================
// EAX=80000007h: Advanced Power Management Information

//========================================
// EAX=80000008h: 
// Virtual and Physical address Sizes
// Returns largest virtual and physical address sizes.

/*
 * Virtual and physical memory sizes.
 */

    cpuid ( 0x80000008, eax, ebx, ecx, edx );
    buffer[0] = eax;    //Virtual and physical memory sizes.
    buffer[1] = ebx;    //reserved
    buffer[2] = ecx;    //reserved
    buffer[3] = edx;    //reserved
    buffer[4] = 0;

// 7-0
    processor->Physical_Address_Size = 
        (unsigned long) ( eax & 0x00FF);

// 15-8
    processor->Virtual_Address_Size = 
        (unsigned long) ((eax >> 8) & 0x00FF);

    //printk("Physical_Address_Size={%d}\n",(unsigned long) processor->Physical_Address_Size);
    //printk("Virtual_Address_Size={%d}\n", (unsigned long) processor->Virtual_Address_Size);

    //...
}

// FPU state
// When the FPU is configured, 
// the only thing left to do is to initialize its registers 
// to their proper states. FNINIT will reset 
// the user-visible part of the FPU stack. 
// see:
// https://wiki.osdev.org/FPU
void x64_init_fpu (void) 
{
    asm volatile ("fninit");
}

// Initialize fpu support and enable SSE.
// Long mode demands that SSE and SSE2 are available, and 
// compilers are free to use the SSE registers instead of 
// the old FPU registers for floating point operations. 
// This means that your kernel will need to have SSE enabled 
// before using any floating point operations.
// see:
// https://wiki.osdev.org/FPU
// Called by halInitialize() in hal.c
int x64_init_fpu_support(void)
{
// + Enable SSE support.
// + Initialize fpu support.

// Structure validation
    if ((void*) processor == NULL){
        printk("x64_init_fpu_support: processor\n");
        return -1;
    }
// has SSE
    if (processor->hasSSE != TRUE){
        printk("x64_init_fpu_support: hasSSE\n");
        return -1;
    }
// has SSE2
    if (processor->hasSSE2 != TRUE){
        printk("x64_init_fpu_support: hasSSE2\n");
        return -1;
    }
// has SSE3
    if (processor->hasSSE3 != TRUE){
        printk("x64_init_fpu_support: hasSSE3\n");
        return -1;
    }
// has x87fpu
// Check the FPU bit in CPUID.
    if (processor->hasX87FPU != TRUE){
        printk("x64_init_fpu_support: hasX87FPU\n");
        return -1;
    }

// Enable SSE.
// + Clear 'TS' bit in cr0.
// TS - Task switched.
// Allows saving x87 task context upon a task switch 
// only after x87 instruction used.
// see: hw1.asm
    EnableSSE();

// Enable
// + Set OSFXSR and OSXMMEXCPT in cr4.
// + Clear EM and Set MP in cr0.

    asm volatile (
        " movq %%cr4, %%rax \n "
        " orl $0x600, %%eax \n "  // Set OSFXSR and OSXMMEXCPT.
        " movq %%rax, %%cr4 \n "

        " movq %%cr0, %%rax \n "
        " andw $0xFFFB, %%ax \n "  // Clear EM
        " orw $0x2, %%ax     \n "  // Set MP
        " movq %%rax, %%cr0  \n " 
        :: );

// #ps
// #bugbug: We are enabling it in kernel-mode. is ti right?
// Initialize fpu support.
// Simply call 'fninit' instruction.

    x64_init_fpu();
 
    return 0;
}

// Set the FPU control word:
// These functions can be used with GCC (or TCC) 
// to perform some FPU operations without 
// resorting to dedicated assembly.
void fpu_load_control_word(const uint16_t control)
{
    asm volatile ("fldcw %0 \n"::"m"(control)); 
}

// x64 disable interrupts.
// maybe inline.
void x64_disable_interrupts (void)
{
    asm ("cli"); 
}

// x64 enable interrupts.
void x64_enable_interrupts (void)
{
    asm ("sti");
}

void x64_iretq (void)
{
    asm ("iretq");
}

void x64_lret (void)
{
    asm ("lret");
}

void x64_cli_hlt(void)
{
    asm (" cli \n \t "); 
    asm (" hlt \n \t ");
}

void x64_stop_cpu (void)
{
    x64_cli_hlt();
}

/*
inline void __invalidate_cache_flush(void);
inline void __invalidate_cache_flush(void)
{
    asm ("wbinvd");
}
*/

// Enable cache.
// credits: barrelfish.
// #todo: Test it on my real machine.

void x64_enable_cache (void)
{
    // #danger

/*
    uint32_t cr0 = 0; 
    unsigned long cr0 = 0; //use this one ??

    asm volatile ("mov %%cr0, %[cr0]" : [cr0] "=r" (cr0) );

    cr0 &= ~CPUX64_CR0_CD;
    cr0 &= ~CPUX64_CR0_NW;
    
    asm volatile ("mov %[cr0], %%cr0" :: [cr0] "r" (cr0) );
 */
}

// Called by init_architecture_dependent() on init.c
int x64_init_intel (void)
{
    //debug_print ("[x64] x64_init_intel:");

    //x64fault_initialize();

    // #bugbug
    // Suspended.
    // We need to teste the effects os this routine in the real machine.
    // See: sysio/hal/arch/x86/x86.h
    // See: sysio/hal/arch/x86/x86.c
    
    //x64_enable_cache();

// Local worker
// Get info from Intel CPU.
    __get_cpu_intel_parameters();


// Setup the usage of syscall in long mode for BSP core only

    x64_setup_syscall64( (unsigned long) &systemcall64 );


// Clear cr8. Allowing all the 16 interrupts.
// #bugbug: 
// We gotta know if the current processor has support for this register.

    x64_load_cr8(0);

    // ...

    return 0;
}

//
// End
//

