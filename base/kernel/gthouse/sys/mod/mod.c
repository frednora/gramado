// mod.c
// see: mod.h
// see: kernel.h
// Created by Fred Nora.

#include <kernel.h>

// Modulo 0.
// see: kernel.h
struct kernel_module_d  *kernel_mod0;

static unsigned long kmList[KMODULE_MAX];


// Image name for the main ring 0 module
const char *mod0_image_name = "BARN    BIN";

// Structure to save the functions imported by the display device driver.
struct mod_fn_d  mod0_modfn;

static int __mod_initialize_first_module(void);
static int __load_mod0_image(const char *image_name, unsigned long image_va);

// ==================================

// mod0: Call the entrypoint of the module

void test_mod0(void)
{
    unsigned long return_value=0;
    unsigned long fn_table_base=0;
    unsigned long mod_sci=0;

    printk ("test_mod0:\n");

    if ((void*) kernel_mod0 == NULL)
        return;
    if (kernel_mod0->magic != 1234)
        return;
    if (kernel_mod0->initialized != TRUE)
        return;

// Entry point validation
    if ((void*) kernel_mod0->entry_point == NULL)
        return;


//
// Calling the module
//

// #test
// Calling the virtual function, and
// getting the return value.

// --------------------
// Reason 1000: Initializing the module.
// IN: caller id, reason, long1, long2, long3

    unsigned long reason = 1000;
    unsigned long long1 = 1234;  // Signature
    // #see: bootblk.h, bootblk.c
    unsigned long long2 = (unsigned long) &bootblk;     // The Boot Block structure
    unsigned long long3 = 0;

    return_value = 
        (unsigned long) kernel_mod0->entry_point(
            0xFF,
            reason, long1, long2, long3 );
    printk ("RETURN: %d\n",return_value);

// --------------------
// Reason 1001: Testing printk function
// IN: caller id, reason, long1, long2, long3
    return_value = 
        (unsigned long) kernel_mod0->entry_point(
            0xFF,
            1001, 1234, 0, 0);    
    printk ("RETURN: %d\n",return_value);

// --------------------
// Reason 1002:
// Exporting the pointer for the function table.
// IN: caller id, reason, long1, long2, long3
    fn_table_base = (unsigned long) &kernel_mod0->fn_table[0];
    return_value = 
        (unsigned long) kernel_mod0->entry_point(
            0xFF,
            1002, 1234, fn_table_base, fn_table_base );    
    printk ("RETURN: %d\n",return_value);

// --------------------
// Reason 1003:
// Exporting the pointer for the module sci.
// This way the module can call routines inside the kernel.
// IN: caller id, reason, long1, long2, long3
    mod_sci = (unsigned long) &ring0_module_sci;
    return_value = 
        (unsigned long) kernel_mod0->entry_point(
            0xFF,
            1003, 1234, mod_sci, mod_sci );    
    printk ("RETURN: %d\n",return_value);


//
// #test
//

// ==============================================

    mod0_modfn.initialized = FALSE;

    // The list of functions imported from the module
    unsigned long fn_list[10];  // #provisory

// Import the function addresses to a given table of functions
    return_value = 
        (unsigned long) kernel_mod0->entry_point(
            0xFF,
            4000, 1234, &fn_list[0], &fn_list[0] );    
    printk ("RETURN: %d\n",return_value);
    printk ("fn_list[0]: %x\n", fn_list[0] ); // The address for the first function
    // ...

    // #todo
    // Setup structure mod_fn_d
    mod0_modfn.fn_module_procedure = (void*) fn_list[0];  // 
    // ...

    //unsigned long msg[10];
    //mod0_modfn.fn_module_procedure(&msg[0]);

    mod0_modfn.used = TRUE;
    mod0_modfn.magic = 1234;
    mod0_modfn.initialized = TRUE;

// #test
// At this point the kernel do not owns the display anymore.
    printk ("test_mod0: gKernelOwnsDisplay = FALSE\n");
    gKernelOwnsDisplay = FALSE;

// #test: 
// Testing the imported function

    unsigned long msg[10];

// #test:
// Getting a message from the kernel and printing it.
// The results are in the message buffer.
// msg[0] returns the message pointer
// msg[1] returns the message size

    msg[0] = 88;  // Service number
    unsigned long lrv;
    lrv = mod0_modfn.fn_module_procedure( (unsigned long) &msg[0] );
    if (lrv == 1234)
    {
        printk("\n");
        printk("---- Message retreived from the module ----\n");
        //printk ("msg[0]={%x} msg[1]={%d}\n", msg[0], msg[1] );

        char *msg_string = (char *) msg[0];
        int msg_size = (int) msg[1];

        printk("String = {%s}\n", msg_string);
        printk("\n");
    }


    msg[0] = 99;  // Service number
    mod0_modfn.fn_module_procedure((unsigned long) msg);

    msg[0] = 100;  // Service number
    mod0_modfn.fn_module_procedure((unsigned long) msg);

    // ...

// ==============================================


    printk ("test_mod0: Done\n");  // done
}

// Handler for ring0 module syscall.
// #warning:
// The module can't use some kind of data, just like
// file descriptors.
// They will have a set of rules to follow.
void *ring0_module_sci( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 )
{
    unsigned long Value = 1234;

    printk("ring0_module_sci: Service number %d\n", number);

// #todo:
// Populate the switch with some good services for modules.

    //switch (number){
    //}

    return (void*) Value;
}

// Setup the first kernel module.
// It is not a dynlinked module.
// This is just a loadable ring0 code with shared symbols.
// Called by I_x64CreateKernelProcess() in x64init.c
static int __mod_initialize_first_module(void)
{
    struct kernel_module_d *m;
    int module_id = KMODULE_MOD0;
    unsigned long module_entry_point_va = (unsigned long) MOD0_ENTRYPOINT_VA;
    const char *name = "km::mod0";
    size_t s=0;

    m = (struct kernel_module_d *) kmalloc( sizeof(struct kernel_module_d) );
    if ((void*) m == NULL){
        printk ("__mod_initialize_first_module: m\n");
        goto fail;
    }
    memset( m, 0, sizeof(struct kernel_module_d) );

// Name
    memset(m->name,0,64);
    ksprintf(m->name,name);
    s = strlen(name);
    m->name_size = s;
    m->name[s] = 0;   // finalize

//#debug
    //printk ("String: {%s}\n",m->name);
    //refresh_screen();
    //while(1){}

// See:
// I_x64CreateWSControlThread()

    //m->thread = (struct thread_d *) tid0_thread;

// info
    //m->info.entry_point = (unsigned long) tid0_thread->initial_rip;
    m->info.dialog_address = 0;
    m->info.function_table_address = 0;

// Put it into the list.
// #todo: Change this name
    m->id = module_id;
    kmList[module_id] = (unsigned long) m;

//
// Entry point
//

// #test
// Virtual function
// The entry point for the ring0 kernel module.
// Using the kernel's address espace.
// See: mod0.h, mod0.c.
    m->entry_point = (unsigned long) module_entry_point_va;

// Finalize the module structure.
    m->used = TRUE;
    m->magic = 1234;
    m->initialized = TRUE;
// See: 
// kernel.h, mod.c
    kernel_mod0 = (struct kernel_module_d *) m; 
    return 0;

fail:
    return (int) -1;
}

// #todo
// Check the information in the elf header.
// Save some of this information in the process structure. 
// see: exec_elf.h and process.h
// OUT: 0 = ok | -1 = fail
static int __load_mod0_image(const char *image_name, unsigned long image_va)
{
    int fileret = -1;

// The virtual address for the module image.
// #warning
// This is a static address. Why not?
// Hack!
    unsigned long ImageAddress = 
        (unsigned long) image_va;  // MOD0_BASE_ADDRESS_VA


// The buffer size for the first ring 0 module
// size = (2MB * 5)
// see: mod.h paging.c

    const unsigned long BUFFER_SIZE_IN_BYTES = 
        (unsigned long) MOD0_BUFFER_SIZE_IN_BYTES;

// Check the validation of the name.
    if ((void*) image_name == NULL){
        panic("__load_mod0_image: image_name\n");
    }
    if (*image_name == 0)
        panic("__load_mod0_image: image_name\n");

/*
// ok
    // Wait for some problem with the AP that was initialized.
    printk("Waiting before load ...\n");
    while(1){}
*/

// ---------------------
// It loads a file into the memory.
// IN:
//     fat_address  = FAT address.
//     dir_addresss = Directory address.
//     dir_entries  = Number of entries in the given directory.
//     file_name    = File name.
//     buffer = Where to load the file. The pre-allocated buffer.
//     buffer_size_in_bytes = Maximum buffer size.
// -----------------
// OUT: 
//    1 = fail 
//    0 = ok

    fileret = 
        (int) fat16LoadFile( 
                VOLUME1_FAT_ADDRESS, 
                VOLUME1_ROOTDIR_ADDRESS, 
                FAT16_ROOT_ENTRIES,    //#bugbug: number of entries.
                image_name, 
                (unsigned long) ImageAddress,
                BUFFER_SIZE_IN_BYTES ); 
    
    /*
    fileret = 
        (int) fat16LoadFile( 
                VOLUME1_FAT_ADDRESS, 
                sdDE.address, 
                512,    //#bugbug: number of entries.
                image_name, 
                (unsigned long) ImageAddress,
                BUFFER_SIZE_IN_BYTES ); 
    */

    /*
    // Wait for some problem with the AP that was initialized.
    printk("Waiting after load ...\n");
    while(1){}
    */

    if (fileret != 0){
        printk("__load_mod0_image: on fat16LoadFile()\n");
        goto fail;
    }

    return 0;

fail:
    return (int) -1;
}

//
// #
// INITIALIZATION
//

// Initialize support for loadable kernel modules.
// Called by x64init.c
// Called by I_kmain(). Needs to return TRUE.

int mod_initialize(void)
{
    int Status = -1;
    register int i=0;

// Initialize the kernel module list
    for (i=0; i<KMODULE_MAX; i++){
        kmList[i] = 0;
    };

//
// The first Kernel module
//

// Load the image for the first loadable kernel module.
// #todo
// Check the information in the elf header.
// Save some of this information in the process structure. 
// see: exec_elf.h and process.h
    Status = (int) __load_mod0_image(mod0_image_name, MOD0_BASE_ADDRESS_VA);
    if (Status < 0){
        printk("__load_mod0_image: on __load_mod0_image()\n");
        goto fail;
    }

// ====================
// Setup the first kernel module.
// It is not a dynlinked module.
// This is just a loadable ring0 thread with shared symbols.

// see: mod.c
    Status = (int) __mod_initialize_first_module();
    // Couldn't initialize first module
    if (Status < 0){
        printk("__load_mod_image: on __mod_initialize_first_module()\n");
    }

    return TRUE;

fail:
    return FALSE;
}

