// mmain.c
// Generic kernel side component for
// the ring3 main subsystem.
// The main file for the ring 0 kernel module.
// The entry point is called by head.c
// #warning: 
// Do not use 'interrupts'. Do done make syscalls.
// Call the kernel symbols directly.
// Created by Fred Nora.

#include "kernel.h"


#define KERNEL_IMAGE_ENTRYPOINT  0x30001000

// kernel sysboltable address.
// Pointer for the table of function pointers
// exported by the base kernel.
unsigned long *kernel_fn_table;
// Function Number
int FN_DIE=0;      //it works
int FN_PUTCHARK=1; //it works
int FN_REBOOT=2;   //it works
int FN_REFESHSCREEN=3;
int FN_PUTCHAR_FGCONSOLE=4;  //(1arg)
// #todo: Call dead thread collector, scheduler ...
// read flags
// read messages
// ...


// #todo: Move this to another place.
struct module_initialization_d  ModuleInitialization;

static unsigned long mmain_procedure(unsigned long msg_buf);

// =====================================================


const char *demo_string = 
    "This is demo string exported by the module to the kernel.\n";


// 4000
// This procedure was exported to the kernel by the module.
// It is a procedure that can be called by the kernel.
// IN: message buffer

static unsigned long mmain_procedure(unsigned long msg_buf)
{
    // #ps: The size pf the buffer is 10 entries.
    unsigned long *msg = (unsigned long *) msg_buf;
    unsigned long ServiceNumber = msg[0];

    newm0_print_string("mmain_procedure:\n");
    newm0_print_string("\n");
    newm0_print_string("-- This is procedure exported by the module\n");
    newm0_print_string("and called by the kernel --\n");
    newm0_print_string("\n");

    switch (ServiceNumber)
    {
        // #test:
        // Returning the address of an exported string and 
        // the size of this string.
        case 88:
            newm0_print_string("[88]\n");

            // Building the response message
            msg[0] = (unsigned long) demo_string;
            msg[1] = (unsigned long) module_strlen(demo_string);
            return (unsigned long) 1234;
            break;

        case 99:
            newm0_print_string("[99]\n");
            break;

        // ...

        default:
            newm0_print_string("[default]\n");
            break;
    };

// ...

    return (unsigned long) 0;
}


int newm0_1001(void)
{
    if (ModuleInitialization.initialized != TRUE){
        goto fail;
    }
    newm0_print_string("newm0_1001: reason 1001\n");

    //for (i=0; i<100; i++)
    //    caller0( (unsigned long) kernel_fn_table[FN_PUTCHARK] );

    //caller0( (unsigned long) kernel_fn_table[FN_DIE] );
    //caller0( (unsigned long) kernel_fn_table[FN_PUTCHARK] );
    //caller0( (unsigned long) kernel_fn_table[FN_REBOOT] );
    //do_int3();
    //caller1( kernel_fn_table[FN_PUTCHAR_FGCONSOLE], 'x');

// #testing printk
    long value = 1234;
    //printk("mod0.bin: Testing printk | value={%d} :)\n",
        //value);

// #testing reboot.
// ok, it's working.
    //printk("mod0.bin: Testing reboot via ports\n");
    //do_reboot();

// Done
    return TRUE;
fail:
    return FALSE;
}

// #todo: Why this name?
// Why this functions is here? Move it to another place.
// OUT: TRUE or FALSE.
int 
newm0_initialize(
    unsigned long long1, 
    unsigned long long2, 
    unsigned long long3 )
{

// The kernel static entry point.
// #bugbug: 
// Static address is not safe. We need a random address.

    unsigned char *pKernelImage = (unsigned char *) KERNEL_IMAGE_ENTRYPOINT;
    unsigned long __table_address = 0;
    int Found = FALSE;
    register int i=0;

    ModuleInitialization.initialized = FALSE;


// Probing for "__GRAMADO__" inside the kernel image.
// see: head_64.asm

    for (i=0; i<100; i++)
    {
        if ( pKernelImage[i+0]  == '_' &&
             pKernelImage[i+1]  == '_' &&
             pKernelImage[i+2]  == 'G' &&
             pKernelImage[i+3]  == 'R' &&
             pKernelImage[i+4]  == 'A' &&
             pKernelImage[i+5]  == 'M' &&
             pKernelImage[i+6]  == 'A' &&
             pKernelImage[i+7]  == 'D' &&
             pKernelImage[i+8]  == 'O' &&
             pKernelImage[i+9]  == '_' &&
             pKernelImage[i+10] == '_')
        {
            // The function table starts here
            __table_address = (unsigned long) &pKernelImage[i+11];
            Found = TRUE;
            break;
        }
    };

    if (Found != TRUE)
        goto fail;

// Symbol table imported from the kernel

    kernel_fn_table = (unsigned long *) __table_address;

// Reinitialize the indexes for safety

    FN_DIE = 0;      //it works
    FN_PUTCHARK = 1; //it works
    FN_REBOOT = 2;   //it works
    FN_REFESHSCREEN = 3;
    FN_PUTCHAR_FGCONSOLE = 4;  //(1arg)
    // ...

    ModuleInitialization.initialized = TRUE;
    return TRUE;

fail:
    ModuleInitialization.initialized = FALSE;
    return FALSE;
}


//
// #
// MAIN FUNCTION
//

// ---------------------------
// mmain:
// Called by kernel_start() in head.c
unsigned long 
mmain (
    unsigned char sc_id,   // system call id
    unsigned long param1,  // reason
    unsigned long param2,  // long1
    unsigned long param3,  // long2
    unsigned long param4 ) // long3
{
// Called by module_crt0() in head.c

    unsigned long reason = (unsigned long) (param1 & 0xFFFF);
    unsigned long long1 = (unsigned long) (param2);
    unsigned long long2 = (unsigned long) (param3);
    unsigned long long3 = (unsigned long) (param4);

    // The msg buffer address comes in the parameters
    // The driver will write into that buffer.
    unsigned long *msg = (unsigned long *) (param4);  // Address for msg buffer

    int Status = -1;
    unsigned long ReturnValue;

    // The entrypoint for the mod0
    unsigned long entrypoint_address = (unsigned long) &module_crt0;

// #todo
// sc_id means the id of the syscall used to
// request services of this module.
// Just some few values are allowed,
// because we only have some few syscall interrupts.
// But we can have some special values indicating that
// the module was called by the kernel or by another module.

    //#debug: only the kernel for now
    if (sc_id != 0xFF)
        goto fail;

// Invalid reason
    if (reason < 0){
        goto fail;
    }

    // param1 = reason
    switch (reason){

        // Initializing the module
        case 1000:

            // Initialize the server functions
            Status = (int) newm0_initialize(long1, long2, long3);
            if (Status == TRUE)
            {
                // #debug
                printk("barn: [1000] Initialization at {%x} OK\n", 
                    entrypoint_address );
                
                // #debug
                printk("barn: [1000] long1={%x} long2={%x} long3={%x}\n", 
                    long1, long2, long3 );
                
                return 1234;
            }

            return (unsigned long) 0;
            break;

        // Testing printk function
        case 1001:
            Status = (int) newm0_1001();
            if (Status == TRUE){
                return 1234;
            }
            return (unsigned long) 0;
            break;

        // #important:
        // The function table imported from the kernel
        case 1002:
            fn_table = (unsigned long *) param4;
            printk("barn: [1002] fn_table {%x}\n", fn_table);
            return (unsigned long) 0;
            //while(1){}
            break;

        // The syscall entrypoint exported by the kernel.
        // This way we can call routines inside the kernel.
        case 1003:
            printk("barn: [1003] mod_sci={%x}\n", param4);
            sci_entry = param4;
            
            // Calling the kernel service.
            // see: kal.c
            // ok, it is working!
            //ReturnValue = (unsigned long) ke_sci(0,0,0,0);
            //printk("mmain.c: ReturnValue={%d} \n", ReturnValue);
            
            //printk("mmain.c: #breakpoint :)\n");
            //while (1){};
            return (unsigned long) 0;
            break;

        // :: Step1
        // Initialize display information
        // Called only by the display server.
        // see: display.c
        case 2001:
            return (unsigned long) display_initialization_phase1( 
                                       param1, param2, param3, param4 );
            break;

        // :: Step2
        // Initialize displey information
        // Called only by the display server.
        // see: display.c
        case 2002:
            return (unsigned long) display_initialization_phase2( 
                                       param1, param2, param3, param4 );
            break;


        // #important:
        // Export well know functions to the kernel.
        // Here we're building a function table.
        case 4000:
            // Check signature
            if (long1 != 1234)
                return 0;
            // #todo: Create a worker

            // Exporting functions
            msg[0] = (unsigned long) &mmain_procedure;
            //msg[1] = (unsigned long) ?;
            // ... (Other function procedures)

            return (unsigned long) 1234;
            break;

            
        // Testing the parameter list
        case 8888:

            // If its not initialized yet
            if (ModuleInitialization.initialized != TRUE){
                newm0_initialize(long1, long2, long3);
            }

            if (ModuleInitialization.initialized == TRUE)
            {
                printk("barn: [8888] Parameters: %d | %d | %d | %d\n",
                    param1, param2, param3, param4 );

                return (unsigned long) 1234;
            }
            return 0;
            break;

        // Invalid reason
        default:
            goto fail;
            break;
    };

fail:
    return (unsigned long) 0;
}

