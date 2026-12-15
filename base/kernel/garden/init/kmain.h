// kmain.h
// Kernel initialization support
// 2015 - Created by Fred Nora.

#ifndef __ENTRY_KMAIN_H
#define __ENTRY_KMAIN_H    1


// Saving the bootblock address passed by the blgram.
extern unsigned long saved_bootblock_base;

// head_64.asm is given us these two values.
// See: head_64.asm.
extern unsigned long saved_boot_magic;

// see: kmain.c
extern struct admin_utsname_d  kernel_utsname;

//
// Error codes during the initialization
//

// #todo:
// Maybe we can store message strings inside the 
// ring 0 module and retreive it in the case of panic().

//
// 1
//

#define Error1_I_initialize_kernel  0x1
// Kernel initialization error codes
// Each code corresponds to a main worker (initialization level).
// Main workers called by I_initialize_kernel().
// [1:1] earlyinit()
#define Error11_earlyinit     0x11  // Early environment setup failure
// [1:2:0] mmInitialize(0)
#define Error120_mmPhase0     0x120  // Memory manager phase 0 failure (heap/stack/memory sizing)
// [1:2:1] mmInitialize(1)
#define Error121_mmPhase1     0x121  // Memory manager phase 1 failure (frame pools/paging)

// [1:3:0] sinitInitialize(0)
#define Error130_sinitPhase0     0x130  // Executive phase 0 failure (font/background/display/linker data)
// [1:3:1] sinitInitialize(1)
#define Error131_sinitPhase1     0x131  // Executive phase 1 failure (scheduler/dispatcher/process/thread setup)
// [1:3:2] sinitInitialize(2)
#define Error132_sinitPhase2     0x132  // Executive phase 2 failure (graphics engine/GUI structures/callbacks)


// [1:4] archinit()
#define Error14_archinit      0x14  // Architecture initialization failure (processor probe/SMP/APIC)
// [1:5] deviceinit()
#define Error15_deviceinit    0x15  // Device initialization failure (PS/2/input targets/consoles)
// [1:6] lateinit()
#define Error16_lateinit      0x16  // Late initialization failure (PTYs/user subsystem/network/modules/init process)

//
// 2
//

#define Error2_I_x64CreateKernelProcess     0x2

//
// 3
//

#define Error3_I_x64CreateInitialProcess    0x3


//
// 4
//

#define Error4_ke_x64ExecuteInitialProcess  0x4

// Extras
#define Error90_breakpoint    0x90  // Debug-only breakpoint


// Initialization support.
struct initialization_d
{

// Current phase
// #todo: Review this thing.
    int current_phase;

// Checkpoints:
// #bugbug: Some names here are deprecated.
    int phase1_checkpoint; 
    int phase2_checkpoint;
    int phase3_checkpoint;

// mm
    int mm_phase0;
    int mm_phase1;
    
// ke
    int ke_phase0;
    int ke_phase1;
    int ke_phase2;

//
// Flags
//

// Se ja podemos usar o dispositivo serial para log.
    int is_serial_log_initialized;
// Se ja podemos usar o console virtual para log.
    int is_console_log_initialized;

// Bootloader display device:
// See: bldisp.c
    int is_bldisp_initialized;

// #todo
    //int is_early_ps2_initialized;
    // int is_blkdev_initialized;
    // ...
    // int is_standard_stream_initialized;


// The kernel can print string into the screen
// only when it owns the display driver.
// When the window server is initialized,
// the kernel is not able to print string into the screen anymore.
// It's because we are not in raw mode anymore.
// In the case of SYSTEM PANIC the kernel needs to get back
// the display ownership to print out the final messages.
// The kernel has the ownership when we are using the
// embedded kernel shell.
    int kernel_owns_display_device;

// The system is operating in headless mode.
// See: config.h
    int headless_mode;

    // ...
}; 

// Externam reference.
// see: init.c
extern struct initialization_d  Initialization;



// #test: For dialog with APs
void welcome_ap_hlt(void);
void welcome_ap_pause(void);


// ::(1)
// The kernel starts at ...
// see: '_kernel_entry_point' in head_64.asm.

// ::(2)
// First function called by the BSP processor.
void I_kmain(int arch_type);

void start_kernel(int arch_type);
void x86_64_start_kernel(int arch_type);

void kmain_execute_initial_thread(void);

#endif    


//
// End.
//

