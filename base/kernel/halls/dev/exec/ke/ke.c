// ke.c
// Top-level kernel initialization routine.
// ke subsystem.
// Created by Fred Nora.

// ke for execution unit?
// The code already contains that core, but it also currently owns a non-trivial amount 
// of display and graphics bootstrap work. That extra work is the main reason KE feels 
// a bit broader than a pure execution unit right now.

// hummm now i got it ... the execution engine lives in the ke/ folder ... 
// but the keInitialize() routine is calling workers outside the ke/ folder.

// The execution engine (the real KE core) lives inside the ke/ folder: 
// processes, threads, dispatcher, scheduler, task-switch, etc.

// The clean entry point for that core is keInitializeIntake().
// The keInitialize() routine, however, is currently acting as a broader orchestration function. 
// In phases 0 and 2 it is calling workers that live outside the pure execution-engine territory 
// (display initialization, graphics infrastructure/gre, windowing/wink, font, background, display-server registration, etc.).


#include <kernel.h>


struct ke_info_d KEInfo;


// ============================
static unsigned long presence_level=32;
static unsigned long flush_fps=30;

// ============================

// Endereços dos charmaps usados:
// Obs: Incluídos na estrutura.
//unsigned long normal_charmap_address;
//unsigned long shift_charmap_address;
//unsigned long control_charmap_address;

// ==========================

//
// Import from linker
//

// Não queremos um tamanho de imagem que
// exceda o tamanho da região de memória mapeada para ela.
// No futuro poderemos usar as informações que estão dentro
// do header ELF.
// See: link.ld
static int ImportDataFromLinker = TRUE;

extern unsigned long kernel_begin(void);
extern unsigned long kernel_end(void);

extern unsigned long code_begin(void);
extern unsigned long code_end(void);

extern unsigned long rodata_begin(void);
extern unsigned long rodata_end(void);

extern unsigned long data_begin(void);
extern unsigned long data_end(void);

extern unsigned long bss_begin(void);
extern unsigned long bss_end(void);

// ==========================


/*
// old
static unsigned long KernelImage_Size=0;
static unsigned long KernelImage_CODE_Size=0;
static unsigned long KernelImage_RODATA_Size=0;
static unsigned long KernelImage_DATA_Size=0;
static unsigned long KernelImage_BSS_Size=0;
*/

unsigned long KernelImage_Size=0;
unsigned long KernelImage_CODE_Size=0;
unsigned long KernelImage_RODATA_Size=0;
unsigned long KernelImage_DATA_Size=0;
unsigned long KernelImage_BSS_Size=0;

// ==========================

//-------------
static void __check_refresh_support(void);
static void __print_resolution_info(void);
static void __check_gramado_mode(void);
static void __import_data_from_linker(void);

static unsigned long __last_tick(void);


//-------------------

static unsigned long __last_tick(void)
{
    return (unsigned long) jiffies;
}

//----------------------------------------------

unsigned long get_update_screen_frequency(void)
{
    return (unsigned long) flush_fps;
}

void set_update_screen_frequency(unsigned long fps)
{
    if (fps==0)   { fps=1; };
    if (fps>=1000){ fps=1000; };

// See: sched.h
    flush_fps = (unsigned long) (fps&0xFFFF);
    presence_level = (unsigned long) (1000/flush_fps);
    presence_level = (unsigned long) (presence_level & 0xFFFF);
}

unsigned long get_presence_level(void)
{
    return (unsigned long) presence_level;
}

void set_presence_level(unsigned long value)
{
    if (value==0)  { value=1; }
    if (value>1000){ value=1000; }
    presence_level = value;
}

// Worker
static void __check_refresh_support(void)
{
// Check if we can use refresh_screen or not.

    PROGRESS("__check_refresh_support\n");

// -------------------------------------------

// No refresh screen yet!
// Ainda nao podemos usar o refresh screen porque a
// flag refresh_screen_enabled ainda nao foi acionada.
// Eh o que vamos fazer agora,
// de acordo com o tamanho da memoria disponivel pra isso.

// ++
// ======================================
// Screen size
// #importante
// Essa rotina calcula a memória que precisamos
// e nos diz se podemos usar o refresh screen.
// Isso habilita o uso do console como verbose para log.

    unsigned long bytes_per_pixel = 0;
    unsigned long pitch = 0;

    refresh_screen_enabled = FALSE;
    screen_size_in_kb = 0;

// #bugbug
// Para os outros casos o pitch será '0'.

    /*
    if ( bootblk.bpp != 24 &&  
         bootblk.bpp != 32 )
    {
        //panic
    }
    */

    // Bytes per pixel and pitch.
    // 24 and 32
    if ( bootblk.bpp == 24 || bootblk.bpp == 32 )
    {
        bytes_per_pixel = (bootblk.bpp / 8); 
        pitch = (unsigned long) (bootblk.deviceWidth * bytes_per_pixel);
    }  

// pitch fail,
// don't stop, the real machine needs some kind of
// message support.

    if (pitch == 0){
        refresh_screen_enabled = FALSE;
        debug_print("Screen size fail. pitch\n");
    }

// ---------------

// Saving:
// Screen size in kb.
// Remember: For now we only have 2048KB mapped for LFB.
// Quantos KB vamos precisar para uma tela nessa resoluçao?

    screen_size_in_kb = 
        (unsigned long) ( (pitch * bootblk.deviceHeight)/1024 );

    // #debug
    //printk ("Screen size: %d KB\n", screen_size_in_kb);
 
// Se a quantidade usada por uma tela nessa resoluçao
// for maior que o que temos disponivel.
// Entao nao podemos habilitar o refresh screen.

    if (screen_size_in_kb >= 2048){
        refresh_screen_enabled = FALSE;
        debug_print("Screen size fail screen_size_in_kb\n");
    }

// ok
// Ok We can use the refresh routine.
// Because we have memory enough for that.

    if (screen_size_in_kb < 2048){
        refresh_screen_enabled = TRUE;  
    }
    
// ======================================
// --

//
// Full console initialization.
//

// We can't live without this.
// But the real machine needs the message support,
// so, we can't stop here. Let's hack for a now.

/*
    if ( refresh_screen_enabled != TRUE )
    {
        debug_print("kernel_main: refresh_screen_enabled != TRUE\n");
        Initialization.is_console_log_initialized = FALSE;
        while(1){asm("hlt");};
        //die(); //we dont have refresh screen support,
    }
*/

// #hack
// #bugbug
// Nesse caso a rotina de refreshscreen vai usar
// um tamanho falso de tela, bem pequeno, que
// cabe na memoria mapeada disponivel.
// Isso sera usado para debug em ambiente
// que tivermos problemas.
// tudo isso se resolvera quando mapearmos memoria
// o suficiente para resoluçoes grandes.

// #todo
// (Screen Extents)
// #todo: 
// We can use the concept of screen extents in this case. 
// It's similar to virtual screens. :)

    if (refresh_screen_enabled != TRUE)
    {
        // Enough for 320x200x32bpp
        fake_screen_size_in_kb = ( (320*4*200)/1024 );
        g_use_fake_screen_size = TRUE;
        refresh_screen_enabled = TRUE;
    }
// -------------------------------------------
}

// Worker
static void __print_resolution_info(void)
{
// Print device info

    printk ("Width:%d Height:%d BPP:%d\n",
        bootblk.deviceWidth,
        bootblk.deviceHeight,
        bootblk.bpp );

// ---------------
// Is it supported?
// #temp
// Supported widths. 800, 640, 320.
/*
    if ( bootblk.deviceWidth != 800 &&
         bootblk.deviceWidth != 640 &&
         bootblk.deviceWidth != 320 )
    {
        debug_print("__print_resolution_info: Unsupported resolution\n");
        panic("__print_resolution_info: Unsupported resolution\n");
    }
*/
}

// Worker
// Called by booting_begin().
static void __check_gramado_mode(void)
{
//-----------
// gramado mode.

// Show gramado mode.
    printk("gramado mode: %d\n",current_mode);

    // #debug
    //refresh_screen();
    //while(1){}

    switch (current_mode){
// #temp
// Supported gramado mode.
    case GRAMADO_JAIL:
    case GRAMADO_P1:
    case GRAMADO_HOME:
        // OK
        break;

// #temp
// Unsupported gramado mode. (yet)
    case GRAMADO_P2:
    case GRAMADO_CASTLE:
    case GRAMADO_CALIFORNIA:

        // #bugbug: 
        // panic and x_panic are not working at this point.
        debug_print("__check_gramado_mode: Unsupported gramado mode\n");
        //panic("__check_gramado_mode: Unsupported gramado mode\n");
        break;

// Undefined gramado mode.
    default:
        // #bugbug: 
        // panic and x_panic are not working at this point.
        debug_print("__check_gramado_mode: Undefined gramado mode\n");
        panic("__check_gramado_mode: Undefined gramado mode\n");
        break;
    };

    // Breakpoint
    //while(1){}
}

// ================================

// #test:
// We are getting data provided by the linker file.
// (dangerous)
static void __import_data_from_linker(void)
{

//
// Configuration do not allow us to operate.
// #ps: But i guess this function is an important safe measure.
//

    if (ImportDataFromLinker != TRUE)
    {
        debug_print("__import_data_from_linker: ImportDataFromLinker\n");
        return;
    }


// Não queremos um tamanho de imagem que
// exceda o tamanho da região de memória mapeada para ela.

    KernelImage_Size = (kernel_end - kernel_begin);
    //printk ("Image Size %d KB \n",KernelImage_Size/1024);

    // .text
    KernelImage_CODE_Size = (code_end - code_begin);
    //printk ("CODE Size %d KB \n",KernelImage_CODE_Size/1024);

    // .rodata
    KernelImage_RODATA_Size = (rodata_end - rodata_begin);
    //printk ("RODATA Size %d KB \n",KernelImage_RODATA_Size/1024);

    // .data
    KernelImage_DATA_Size = (data_end - data_begin);
    //printk ("DATA Size %d KB \n",KernelImage_DATA_Size/1024);

    // .bss
    KernelImage_BSS_Size = (bss_end - bss_begin);
    //printk ("BSS Size %d KB \n",KernelImage_BSS_Size/1024);

    // Limit 1 MB
    // The kernel image is too long.
    // Scenario 1: the size really became > 1 MB
    // Scenario 2: one of the imported symbols is wrong
    // 
    if ( KernelImage_Size/1024 > 1024 )
    {
        debug_print("__import_data_from_linker: Image size\n");
        x_panic("__import_data_from_linker: Image size\n");
        // #bugbug: Probably panic function is not working at this point yet
        //panic("Error 0x04: Image size\n");
    }
       
    // Address limit for the kernel image.
    // See: x64gva.h
    if (kernel_end > KERNEL_HEAP_START)
    {
        debug_print("__import_data_from_linker: kernel_end\n");
        x_panic("__import_data_from_linker: kernel_end\n");
        // #bugbug: Probably panic function is not working at this point yet
        //panic("Error 0x04: kernel_end\n");
    }

    // #debug: breakpoint
    //while(1){}
}

unsigned long keGetSystemMetrics(int index)
{
    if (index <= 0){
        return (unsigned long) 0;
    }
    return (unsigned long) doGetSystemMetrics(index);
}

void keDie(void)
{
    die();
}

void keSoftDie(void)
{
    soft_die();
}

int keIsQemu(void)
{
    return (int) isQEMU();
}

// #todo
// Explain this.
// We gotta permission to do that.
int keCloseInitProcess(void)
{
    tid_t SenderTID = 0;  // ?
    tid_t TargetTID = -1;  // Undefined

    if ((void*) InitThread == NULL){
        goto fail;
    }
    if (InitThread->magic != 1234){
        goto fail;
    }
    TargetTID = (int) InitThread->tid;

    // #debug
    printk("#test: Sending CLOSE to init.bin\n");

// Send
// IN: SenderTID, TargetTID, msg code, long1, long2
    ipc_post_message_to_tid(
        (tid_t) SenderTID, (tid_t) TargetTID, (int) MSG_CLOSE, 0, 0 );

    return 0;

fail:
    return (int) -1;
}

// Wrapper
int keReboot(void)
{
    unsigned long Flags = 0;

    system_state = SYSTEM_RESTART;

// Call a safe implementation of this routine
// See: system.c
    return (int) do_reboot(Flags);
}

// Wrapper
struct te_d *keCreateProcess ( 
    struct cgroup_d *cg,
    unsigned long base_address, 
    unsigned long priority, 
    ppid_t ppid, 
    const char *name, 
    unsigned int cpl,
    unsigned long pml4_va,
    unsigned long pdpt0_va,
    unsigned long pd0_va,
    personality_t personality )
{
    struct te_d *p;   // Process structure

    p = (struct te_d *) create_process ( 
        cg,
        base_address, 
        priority, 
        ppid, 
        name, 
        cpl,
        pml4_va,
        pdpt0_va,
        pd0_va,
        personality 
    );

    if ((void*) p == NULL)
    {
        //#debug
        return NULL;
    }

    return (struct te_d *) p;
}

// Wrapper
struct thread_d *keCreateThread ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl )
{
    struct thread_d *t;

    // #todo
    t = (struct thread_d *) create_thread(
        thread_type,
        cg,
        init_rip,
        init_stack,
        pid,
        name,
        cpl
    );

    if ((void*) t == NULL){
        // #debug
        return NULL;
    }

    return (struct thread_d *) t;
}


// Called by main to execute the first process
// See: ke/x64init.c
// Never returns.
int ke_x64ExecuteInitialProcess(int cpu_id)
{
    serial_printk("ke_x64ExecuteInitialProcess:\n");

    // #ps: Called only during the initialization of the BSP.
    // APs have a different initialization routine.
    if (cpu_id == 0){
        I_x64ExecuteInitialProcess(cpu_id);
    } else { 
        panic ("ke_x64ExecuteInitialProcess: cpu_id\n");
    }

    return (int) -1;
}

// Called by I_initKernelComponents().
// Levels:
// [1:3:0]
// [1:3:1]
// [1:3:2]
int keInitializeIntake(void)
{
    //int Status = FALSE;

    //PROGRESS("keInitializeIntake:\n");

// Init dispatcher
    init_dispatch();

// Init scheduler.
// See: sched/sched.c
    init_scheduler(0);

// Init taskswitch
    init_ts();

// Init processes and threads, 
// See: process.c and thread.c
    init_processes();
    init_threads();    

// #todo: Init IPC and Semaphore.
    //ipc_init();
    //create_semaphore(); 

// queue
// #deprecated ?

    queue = NULL;

// #debug 
// A primeira mensagem só aparece após a inicialização da runtime
// por isso não deu pra limpar a tela antes.

#ifdef BREAKPOINT_TARGET_AFTER_MK
    printk ("#breakpoint: after keInitializeIntake");
    die();
#endif

    return TRUE;
}

//
// #
// INITIALIZATION
//

// --------------------------------
// Initialize ke phase 0.
// + kernel font.
// + background.
// + refresh support.
// + show banner and resolution info.
// + Check gramado mode and grab data from linker.
// + Initialize bootloader display device.
// --------------------------------
// Initialize ke phase 1.
// + Calling I_x64main to 
//   initialize a lot of stuff from the 
//   current architecture.
// + PS2 early initialization.
// --------------------------------
// Initialize ke phase 2
// + Initialize background
// + ...
//
// OUT: 
// TRUE or FALSE

// Levels:
// + [1:3:0] keInitialize(0)
// + [1:3:1] keInitialize(1)
// + [1:3:2] keInitialize(2)

int keInitialize(int phase)
{
// Called by I_initialize_kernel() in kmain.c.

    int Status=FALSE;

    // Phase 0: 
    // Architecture independent.
    // >> Debug and display support.
    if (phase == 0){

        // serial_printk("phase %d\n",phase);

        KEInfo.initialized = FALSE;
        KEInfo.processes_created = 0;
        KEInfo.threads_created = 0;

        // kernel font
        wink_initialize_default_kernel_font();
        // Initializing background for the very first time.
        wink_initialize_background();
        // Setup refresh/flush support.
        // Flush data into the lfb.
        __check_refresh_support();
        // Now we have console debug
        Initialization.is_console_log_initialized = TRUE;

        // Print banner but do not clear the screen.
        wink_show_banner(FALSE);

        // Print resolution info
        debug_print("ke 0: 1\n");
        __print_resolution_info();

        // Check gramado mode
        debug_print("ke 0: 2\n");
        __check_gramado_mode();

        // Import data from linker.
        debug_print("ke 0: 3\n");
        __import_data_from_linker();

        // Initialize the device drivers for the display controllers.
        // See: display.c
        debug_print("ke 0: 4\n");
        displayInitialize();

        goto InitializeEnd;

    // Phase 1: 
    // It depends on the architecture. 
    // >> Process and thread support.
    } else if (phase == 1) {

        // Initialize ns phase 0.
        ns_initialize(0);

        // serial_printk("phase %d\n",phase);

        // Starting with some architecture independent stuff.

        // Threads counter
        UPProcessorBlock.threads_counter = 0;

        // Architecture dependent stuff.

        // Initialize the current architecture.
        // Change name to I_arch_initialize();
        // See: ke/x64init.c
        Status = (int) I_x64_initialize();
        if (Status != TRUE){
            goto fail;
        }

        // while(1){}

        goto InitializeEnd;

    // Phase 2: 
    // Architecture independent. 
    // >> Device drivers and 3d graphics support.
    } else if (phase == 2){

        // serial_printk("phase %d\n",phase);

        //================================
        // Initialize all the kernel graphics support.
        // Initialize all the kernel graphics support.
        // some extra things like virtual terminal and tty.
        // #todo: rever essa inicializaçao.
        // See: graphics.c
        // ================================
        // Initialize window server manager.
        // ws.c
        // #debug:  
        // Esperamos alcaçarmos esse alvo.
        // Isso funcionou gigabyte/intel
        // Vamos avançar
        // Quem chamou essa funçao foi o começo da inicializaçao do kernel.
        // Retornamos para x86main.c para arch x86.
        // See: drivers/ws.c
        // Initialize ws callback support.
        // see: callback.c

        //PROGRESS(":: kgws, ws, ws callback\n"); 
        // Graphics infrastruture.
        // see: wink/gre/gre.c
        gre_initialize();
        // Desktop stuff.
        // Ring0 components for the display server.
        
        // #todo
        // This is the gui structure,
        gui = (void *) kmalloc(sizeof(struct gui_d));
        if ((void *) gui == NULL){
            panic("ke.c: [FAIL] gui\n");
        }

        // See: ws.h
        // hostname:Displaynumber.Screennumber
        // gramado:0.0

        // #todo: Move to evi/?
        // display and screen
        current_display = 0;
        current_screen = 0;

        // Display server registration support.
        // See: dispsrv.c
        ds_init();

        // Initialize the callback support
        callbackInitialize();

        // Final message before jumping to init process.
        //PROGRESS("keInitialize: phase 2\n");
        //printk("keInitialize:  phase 2\n");
        //#debug
        //while(1){}

        // Clear the screen again
        wink_initialize_background();

        // ==========================
        // Network support.
        // ?? At this moment we already initialized the e1000 driver.
        // See: network.c
        // networkInit();

        KEInfo.initialized = TRUE;

        goto InitializeEnd;

    // Wrong phase number
    } else {
        serial_printk("phase %d: Wrong phase number\n",phase);
        goto fail;
    };

InitializeEnd:
    return TRUE;
fail:
    debug_print("keInitialize: fail\n");
    return FALSE;
}

