// sinit.c
// Created by Fred Nora.

#include <kernel.h>

//
// iretq to enter in user mode.
// See: 
// Intel: x86_64.asm
// ...
//

extern void arch_enter_user_mode (
    unsigned long entry_point_va, 
    unsigned long ring3_rsp );


// Task switching support.
// See: hw2.asm
extern void turn_task_switch_on(void);
extern void x64_clear_nt_flag(void);

// private
static int InitialProcessInitialized = FALSE;


// The command line for init.bin.
// These are the cmdline options for the init process.
// Passed via stdin.

// mode=server   | Run embedded server.
// mode=headless | Headless mode. No cmdline interpreter.
// mode=desktop  | Run the cmdline interpreter.
// --reboot = Reboot the machine.
// --shutdown = Shutdown the machine.


// #todo
// IMPORTANT!
// The options here can't cause conflict with the run-level options.
// The kernel cmdline will only do some refinements,
// respecting the run-level's choices.

//const char *initbin_cmdline_server   = "INIT.BIN: mode=server";
//const char *initbin_cmdline_desktop  = "INIT.BIN: mode=desktop";
//const char *initbin_cmdline_reboot   = "INIT.BIN: mode=reboot";
//const char *initbin_cmdline_shutdown = "INIT.BIN: mode=shutdown";
//const char *initbin_cmdline_headless = "INIT.BIN: mode=headless";
//const char *initbin_cmdline_cli      = "INIT.BIN: mode=cli";
const char *initbin_cmdline_default      = "INIT.BIN: mode=nothing";

//Onde ficam os códigos e arquivos de configuração usados na inicialização.
//A ideia é que se a inicialização precisar de algum arquivo, deve procurá-lo
//nos diretórios previamente combinados.
//melhor que sejam poucos e que sempre sejam os mesmos.

#define INIT_ROOT_PATH  "/"
#define INIT_BIN_PATH   "/BIN"
//...

// The default name for the init process
const char *kernel_process_default_name = "KERNEL-PROCESS";

// -------------------
// The default name for the init process
const char *init_process_default_name = "INIT-PROCESS";
// Image name for the init process. INIT.BIN
const char *init_image_name = "INIT    BIN";

// =========================================

//
// == Private functions: Prototypes ========
//

static int __setup_stdin_cmdline(void);
static int I_initKernelComponents(void);
static int __load_initbin_image(unsigned long image_va);
static int I_x64CreateTID0(void);

// =========================================

/*
// #deprecated
// local
// Call a mm routine for that.
void x64init_load_pml4_table(unsigned long phy_addr)
{
    asm volatile ("movq %0,%%cr3"::"r"(phy_addr));
}
*/

// Setup stdin file.
// Clean the buffer.
// Set the offset position.
// See: kstdio.c
static int __setup_stdin_cmdline(void)
{

// #todo: Maybe we need a bigger cmdline.
    char cmdline[64];

    memset(cmdline, 0, 64);

// Write
// Put the command line string into the local buffer.

    // #debug
    //printk("k: Initializing cmdline\n"); 

// Run both modes, cmdline and then server mode.
// #todo: We can copy a different comand line depending on
// the runlevel number.

// #todo:
// When we set g_product_type?
// see: kmain.c and config/product.h
    switch (g_product_type)
    {
        // Headless
        case PT_GRAMADO_HYPERVISOR_HEADLESS:
        case PT_GRAMADO_SERVER_HEADLESS:
        case PT_GRAMADO_WORKSTATION_HEADLESS:
        case PT_GRAMADO_DESKTOP_HEADLESS:
        case PT_GRAMADO_IOT_HEADLESS:
            crt_sprintf( cmdline, initbin_cmdline_default );
            break;

        // CLI
        case PT_GRAMADO_HYPERVISOR_CLI:
        case PT_GRAMADO_SERVER_CLI:
        case PT_GRAMADO_WORKSTATION_CLI:
        case PT_GRAMADO_DESKTOP_CLI:
        case PT_GRAMADO_IOT_CLI:
            crt_sprintf( cmdline, initbin_cmdline_default );
            break;

        // Desktop experience
        case PT_GRAMADO_HYPERVISOR:
        case PT_GRAMADO_SERVER:
        case PT_GRAMADO_WORKSTATION:
        case PT_GRAMADO_DESKTOP:
        case PT_GRAMADO_IOT:
            crt_sprintf( cmdline, initbin_cmdline_default );
            break;
        // ...

        // CLI mode for init process.
        default:
            crt_sprintf( cmdline, initbin_cmdline_default );
            break;
    };


/*
// Running only in servermode.
// Good for headless machine.
    crt_sprintf(
        cmdline, 
        "INIT.BIN: --server");
*/

    if ((void*) stdin == NULL){
        goto fail;
    }
    if (stdin->magic != 1234){
        goto fail;
    }

/*
The old way treating stdin as a regular file.
// Rewind
    k_fseek( stdin, 0, SEEK_SET );
// Write into the file
    file_write_buffer( stdin, cmdline, 64 );
*/

// -- stdin is a tty --------

    struct tty_d *in_tty = stdin->tty;

    if ((void*) in_tty == NULL)
        goto fail;

    if (in_tty->magic != TTY_MAGIC)
        goto fail;

// push cmdline bytes into the raw queue
    size_t len = strlen(cmdline);
    size_t i=0;
    for (i=0; i < len; i++) {
        tty_queue_putchar(&in_tty->raw_queue, cmdline[i]);
    };
    // simulate Enter, so crt0 / init sees a full line
    // tty_queue_putchar(&tty->raw_queue, '\n');
    return 0;

fail: 
    return (int) -1;
}

// Local worker.
// The virtual address for the base of the image.
// ps: We are using the kernel page directories now,
// this way but we're gonna clone the kernel pages
// when creating the init process.
// FLOWERTHREAD_BASE = 0x00200000
// See: x64gva.h
// #bugbug:
// Por que esse endereço está disponível para uso?
// Por que não precisamos alocar memoria para esse processo?
// Porque estamos usando 512 páginas?
// Talvez seja porque a gerência de memória
// reservou esse espaço de 2mb para o primeiro processo em ring3
// na hora de mapear as regiões principais da memória ram.
// #todo
// Check the information in the elf header.
// Save some of this information in the process structure. 
// see: exec_elf.h and process.h
static int __load_initbin_image(unsigned long image_va)
{

// The virtual address for the init process image.
// #bugbug
// Estamos carregando a imagem na marca de 2MB virtual,
// que significa 32MB fisico.
// e ainda nem criamos o processo init.
// No espaço de endereçamento do kernel, virtual e fisico
// sao iguais para esse endereço.
// #bugbug
// Explain it better.
    unsigned long ImageAddress = 
        (unsigned long) image_va;  //FLOWERTHREAD_BASE;

// #bugbug
// We have a limit for the image size.
    unsigned long BUGBUG_IMAGE_SIZE_LIMIT = (512 * 4096);

    int Status = -1;

// Check the validation of the name.
    if ((void*) init_image_name == NULL){
        panic("__load_initbin_image: init_image_name\n");
    }


// #test
// #todo
// Here we can have more options. Just like:
// + /INIT.BIN
// + /GRAMADO/INIT.BIN
// + /DE/INIT.BIN

// Our function options are:
// + fat16LoadFile()
// + fsLoadProgramFromDE()
// + fsLoadProgramFromGRAMADO()
// See: fsload.c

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

    Status = 
        (int) fat16LoadFile( 
                VOLUME1_FAT_ADDRESS, 
                VOLUME1_ROOTDIR_ADDRESS, 
                FAT16_ROOT_ENTRIES,    //#bugbug: number of entries
                init_image_name, 
                (unsigned long) ImageAddress,  // buffer
                BUGBUG_IMAGE_SIZE_LIMIT );     // buffer limits

    if (Status != 0){
        printk("__load_initbin_image: on fat16LoadFile()\n");
        goto fail;
    }

// OUT: 
//   -1 = fail 
//    0 = ok

    return 0;

fail:
    return (int) -1;
}

// Load INIT.BIN.
// Create a process for the first ring3 process.
// + Carrega a imagem do primeiro processo que vai rodar em user mode.
// + Configura sua estrutura de processo.
// + Configura sua estrutura de thraed.
// Não passa o comando para o processo.
// This is a ring 3 process.
// It loads the first ring3 program, the INIT.BIN.

int I_x64CreateInitialProcess(void)
{
    pid_t InitProcessPID = -1;

    printk("I_x64CreateInitialProcess: <<<\n");

    InitialProcessInitialized = FALSE;

    if (system_state != SYSTEM_BOOTING){
        printk ("I_x64CreateInitialProcess: system_state\n");
        return FALSE;
    }

// #todo
// Check the information in the elf header.
// Save some of this information in the process structure. 
// see: exec_elf.h and process.h
// #bugbug
// Estamos carregando a imagem na marca de 2MB virtual,
// que significa 32MB fisico.
// Estamos carregando a imagem na marca de 2MB
// e ainda nem criamos o processo init.
// No espaço de endereçamento do kernel, virtual e fisico
// sao iguais para esse endereço.

    int ret0 = -1;
    ret0 = (int) __load_initbin_image(FLOWERTHREAD_BASE);
    if (ret0 != 0){
        printk("I_x64CreateInitialProcess: Coldn't load INIT.BIN\n");
        return FALSE;
    }

// Creating init process.
// > Cria um diretório que é clone do diretório do kernel base 
// Retornaremos o endereço virtual, para que a função create_process possa usar 
// tanto o endereço virtual quanto o físico.
// > UPROCESS_IMAGE_BASE;
// #todo
// temos que checar a validade do endereço do dir criado
// antes de passarmos..

    void *init_pml4_va = (void *) CloneKernelPML4();

    if (init_pml4_va == 0){
        printk("I_x64CreateInitialProcess: init_pml4_va\n");
        return FALSE;
    }

    init_mm_data.pml4_va = init_pml4_va;  // #todo: type.
    init_mm_data.pml4_pa = 
        (unsigned long) virtual_to_physical( 
                            init_pml4_va, 
                            gKernelPML4Address );

    if (init_mm_data.pml4_pa == 0){
        printk("I_x64CreateInitialProcess: init_mm_data.pml4_pa\n");
        return FALSE;
    }

    // ...

    init_mm_data.used = TRUE;
    init_mm_data.magic = 1234;

// ===========================================

//
// Create init process
//

// #todo
// Comment about the properties of this process.

    unsigned long BasePriority = PRIORITY_SYSTEM_THRESHOLD;
    unsigned long Priority     = PRIORITY_SYSTEM_THRESHOLD;

    TEInitProcess = 
        (void *) create_process ( 
                    NULL,  
                    (unsigned long) FLOWERTHREAD_BASE,  //0x00200000 
                    BasePriority, 
                    (int) TEKernelProcess->pid, 
                    init_process_default_name, 
                    RING3, 
                    (unsigned long) init_pml4_va,
                    (unsigned long) kernel_mm_data.pdpt0_va,
                    (unsigned long) kernel_mm_data.pd0_va,
                    PERSONALITY_POSIX 
                );

// validation
    if ((void *) TEInitProcess == NULL){
        printk("I_x64CreateInitialProcess: TEInitProcess\n");
        return FALSE;
    }
    if (TEInitProcess->used != TRUE || TEInitProcess->magic != 1234)
    {
        printk("I_x64CreateInitialProcess: TEInitProcess validation\n");
        return FALSE;
    }

// #bugbug: 
// Who gave this pid to this process? create_process did?

    InitProcessPID = (pid_t) TEInitProcess->pid;
    if (InitProcessPID != GRAMADO_PID_INIT){
        printk ("I_x64CreateInitialProcess: InitProcessPID\n");
        return FALSE;
    }

// Initialize the thread support for this process
    TEInitProcess->flower = NULL;
    TEInitProcess->extra = NULL;
    TEInitProcess->threadListHead = NULL;
    TEInitProcess->thread_count = 0;

// Security Access Token

    // users #todo
    // ...

    // Group of users
    TEInitProcess->primary_token.gid = (gid_t) GID_DEFAULT;

// The init process is a system application.
    TEInitProcess->type = PROCESS_TYPE_SYSTEM;

    TEInitProcess->base_priority = BasePriority;    
    TEInitProcess->priority = Priority;

// -----------------------------------------------
// init_mm_data

    if ( init_mm_data.used != TRUE || 
         init_mm_data.magic != 1234 )
    {
        printk ("I_x64CreateInitialProcess: init_mm_data validation\n");
        return FALSE;
    }

// -----------------------------------------------

// Esse foi configurado agora.
    TEInitProcess->pml4_VA = init_mm_data.pml4_va;
    TEInitProcess->pml4_PA = init_mm_data.pml4_pa; 

// Herdado do kernel
    TEInitProcess->pdpt0_VA = kernel_mm_data.pdpt0_va;
    TEInitProcess->pdpt0_PA = kernel_mm_data.pdpt0_pa; 

// Herdado do kernel
    TEInitProcess->pd0_VA = kernel_mm_data.pd0_va;
    TEInitProcess->pd0_PA = kernel_mm_data.pd0_pa; 

    fs_initialize_process_cwd(InitProcessPID, "/");

//====================================================
// Create thread

// Criamos um thread em ring3.
// O valor de eflags é 0x3200. The app is gonna change that.
// The flower thread of the first ring 3 process.
// See: ithread.c
// Struct, and struct validation.

    InitThread = (struct thread_d *) create_init_thread();
    if ((void *) InitThread == NULL){
        printk ("I_x64CreateInitialProcess: InitThread\n");
        return FALSE;
    }
    if ( InitThread->used != TRUE || InitThread->magic != 1234 )
    {
        printk("I_x64CreateInitialProcess: InitThread validation\n");
        return FALSE;
    }
// Invalid TID.
// Tem que ser a primeira thread.
// INIT_TID
    if (InitThread->tid != 0){
        printk("I_x64CreateInitialProcess: InitThread->tid\n");
        return FALSE;
    }

// Invalid 'thread environment id' (fka PID)
    if (InitThread->tgid != GRAMADO_PID_INIT){
        printk ("I_x64CreateInitialProcess: InitThread->tgid\n");
        return FALSE;
    }


// Initial flags
    InitThread->flags |= TF_INIT;
    InitThread->flags |= TF_SYSTEM_THREAD;
    // ...


//
// Paging
//

// Herdando do processo configurado logo antes.
    InitThread->pml4_VA  = TEInitProcess->pml4_VA;
    InitThread->pml4_PA  = TEInitProcess->pml4_PA;
    InitThread->pdpt0_VA = TEInitProcess->pdpt0_VA;
    InitThread->pdpt0_PA = TEInitProcess->pdpt0_PA;
    InitThread->pd0_VA   = TEInitProcess->pd0_VA;
    InitThread->pd0_PA   = TEInitProcess->pd0_PA;

// #todo 
// #bugbug
    //InitThread->tss = current_tss;

// ===========================

// #todo #bugbug
//registra um dos servidores do gramado core.
    //server_index, process, thread

    //ipccore_register ( 
        //(int) 0, 
        //(struct te_d *) TEInitProcess, 
        //(struct thread_d *) InitThread ); 

    InitThread->pe_mode = PE_MODE_EFFICIENCY;


    // #test
    // Maybe we can setup a pointer for a 'system routine'.
    // This function will be called right before the thread 
    // goes to user mode. It will be called by the kernel.
    // At this point we can pass this pointer to 
    // the Assembly and this routine will be called 
    // in the future, right before the thread goes to user mode.

    // ex:
    // InitThread->fn_system_routine = (unsigned long) &init_system_routine;


// ===========================

// Set the flower thread for the init process.
    TEInitProcess->flower = InitThread;
// Initialize the list of threads for this process.
    TEInitProcess->threadListHead = InitThread;
    TEInitProcess->thread_count = 1;  // flower thread is the first.

// Set the current process (Canonical value)
    // IN: pid, cou id
    set_current_process(InitProcessPID, 0);

// Set the current thread for this core

    lapic_info[0].current_tid = (tid_t) InitThread->tid;

// Done:
// Now We already have one valid user mode process.
// The caller can run this thread if he wants to.
    InitialProcessInitialized = TRUE;
    return TRUE;
}

// =========================================
// ::(3)
// Passa o comando para o primeiro processo em user mode.
// Esse processo ja foi previamente configurado.
// Called by ke_x64ExecuteInitialProcess in ke.c.
void I_x64ExecuteInitialProcess(int cpu_id)
{
    struct thread_d *t;
    register int i=0;
    int Status = -1;
    tid_t TID = -1;

    // #debug
    PROGRESS("I_x64ExecuteInitialProcess:\n");
    //PROGRESS("::(3)\n");   
    //debug_print("I_x64ExecuteInitialProcess:\n");

    printk ("I_x64ExecuteInitialProcess:\n");

// #ps: Called only during the initialization of the BSP.
// APs have a different initialization routine.
    if (cpu_id != 0){
        panic ("I_x64ExecuteInitialProcess: cpu_id\n");
    }

    // #debug
    //panic("I_x64ExecuteInitialProcess: breakpoint :)");

    if (system_state != SYSTEM_BOOTING){
        panic ("I_x64ExecuteInitialProcess: system_state\n");    
    }

// Se essa rotina foi chamada antes mesmo
// do processo ter sido devidamente configurado.
    if (InitialProcessInitialized != TRUE){
        debug_print("I_x64ExecuteInitialProcess: InitialProcessInitialized\n");
        panic      ("I_x64ExecuteInitialProcess: InitialProcessInitialized\n");
    }
    //if (InitialProcessInitialized != TRUE){
    //    debug_print ("I_x64ExecuteInitialProcess: InitialProcessInitialized\n");
    //    panic       ("I_x64ExecuteInitialProcess: InitialProcessInitialized\n");
    //}

// Setup c0/  (Again)
// Change the foreground console.
    console_set_current_virtual_console(CONSOLE0);

// Setup command line for the init process.
    Status = (int) __setup_stdin_cmdline();
    if (Status < 0){
        panic("I_x64ExecuteInitialProcess: cmdline\n");
    }

// The first thread to run will the flower thread 
// of the init process. It is called InitThread.

    t = (struct thread_d *) InitThread; 

    if ((void *) t == NULL){
        panic("I_x64ExecuteInitialProcess: t\n");
    }
    if ( t->used != TRUE || t->magic != 1234 ){
        panic("I_x64ExecuteInitialProcess: t validation\n");
    }

    TID = (tid_t) t->tid;
    if (TID < 0 || TID > THREAD_COUNT_MAX){
        panic("I_x64ExecuteInitialProcess: TID\n");
    }

// It its context is already saved, 
// so this is not the fist time.
    if (t->context_saved != FALSE){
        panic("I_x64ExecuteInitialProcess: context_saved\n");
    }

// Set the curren thread for this core
// IN: tid, core id
    set_current_thread(TID, 0);

// Set the clobal foreground thread
    set_foreground_thread(TID);

// State
// The thread needs to be in Standby state.
    if (t->state != STANDBY){
        printk("I_x64ExecuteInitialProcess: state tid={%d}\n", TID );
        die();
    }

// :: MOVEMENT 2 ( Standby --> Running )

    if (t->state == STANDBY){
        t->state = RUNNING;
        debug_print("I_x64ExecuteInitialProcess: Now RUNNING!\n");
    }

//
// Current process
//

// Check the 'thread environment id' (PID) 
// into our 'thread environment' (process) structure.
    if (t->te->pid != GRAMADO_PID_INIT){
        panic("I_x64ExecuteInitialProcess: t->te->pid\n");
    }
    // IN: pid, core id
    set_current_process(GRAMADO_PID_INIT, 0);

// List
// Dispatcher ready list.
// #ps: Maybe it is not used.
    for ( i=0; i < PRIORITY_MAX; i++ ){
        dispatcherReadyList[i] = (unsigned long) t;
    };

// Counting the type of the dispatching criteria.
    IncrementDispatcherCount(SELECT_IDLE_COUNT);

// Clear nested task flag.
// Bit 14, 0x4000.
// We're in 64bit,
// but in 32bit systems, if we don't clear this flag,
// an iret will cause taswitching.
// See: headlib.asm
    x64_clear_nt_flag();

// CLTS — Clear Task-Switched Flag in CR0
// The processor sets the TS flag every time a task switch occurs. 
// For taskswitching via hardware i guess.
// see:
// https://www.felixcloutier.com/x86/clts
    asm volatile ("clts \n");

// #todo 
// check this
// turn_task_switch_on:
//  + Creates a vector for timer irq, IRQ0.
//  + Enable taskswitch. 

    turn_task_switch_on();

// #todo
// Isso deve ser liberado pelo processo init
// depois que ele habilitar as interrupções.
    
    //taskswitch_lock();
    //scheduler_lock();

// The right memory environment for the Init Process.
// Setup cr3.
// This is a Physical address.
// See: x64.c
// Reload tlb.
// See: https://en.wikipedia.org/wiki/Translation_lookaside_buffer
// #bugbug: Check this.

    unsigned long __pml4_pa = (unsigned long) t->pml4_PA;
    // Set CR3 register
    x64mm_load_pml4_table(__pml4_pa);
    // Refresh CR3 (Reload TLB)
    x64mm_refresh_cr3();

// #importante
// Mudamos para a última fase da inicialização.
// Com isso alguns recursos somente para as fases anteriores
// deverão ficar indisponíveis.

// -------------------------------
// Starting phase 4.
    Initialization.current_phase = 4;

// =============
// # go!
// Nos configuramos a idle thread em user mode e agora vamos saltar 
// para ela via iret.
// #todo:
// #importante:
// Podemos usr os endereços que estão salvos na estrutura.
// #bugbug:
// temos a questão da tss:
// será que a tss está configurada apenas para a thread idle do INIT ??
// temos que conferir isso.
// base dos arquivos.
// #todo
// Rever se estamos usando a base certa.
// sm.bin (ELF)
// See: fs.c

// #bugbug
// O processo init deve ter suas proprias tabelas de paginas.
// checar um endereço usando a tabela de paginas do kernel
// esta errado.
// >>> Mas logo acima, acabamos de mudar as tabelas.

    int elfStatus = -1;
    elfStatus = (int) fsCheckELFFile((unsigned long) FLOWERTHREAD_BASE);
    if (elfStatus < 0)
    {
        debug_print("I_x64ExecuteInitialProcess: .ELF signature\n");
        panic      ("I_x64ExecuteInitialProcess: .ELF signature\n");
    }

/*
// ==============
// #test
// ok. It's working fine.
// Testing the structure in exec_elf.h

// #todo
// Create a helper for this routine.

    struct elf_header_64bit_d *elf_header;

    // The base of the image.
    // The header is in the top.
    elf_header = (struct elf_header_64bit_d *) FLOWERTHREAD_BASE;

// signature
    printk ("Signature: %c %c %c \n",
        elf_header->e_ident[1],     // 'E'
        elf_header->e_ident[2],     // 'L'
        elf_header->e_ident[3] );   // 'F'

// file class
// 1 = 32 bit, 2 = 64 bit
    if( elf_header->e_ident[EI_CLASS] != ELFCLASS64 )
    {
        //
    } 
    printk ("Class: %x\n", elf_header->e_ident[EI_CLASS]);

// type
// 1 = relocatable, 2 = executable, 3 = shared, 4 = core
    if( elf_header->e_type != ET_EXEC )
    {
        //
    }
    printk ("Type: %x\n", elf_header->e_type);

// machine
// x86  3 | IA-64  0x32 | x86-64  0x3E(62)
    if( elf_header->e_machine != EM_X86_64 )
    {
        //
    }
    printk ("Machine: %x\n", elf_header->e_machine);

// entry
    if( elf_header->e_entry != FLOWERTHREAD_ENTRYPOINT )
    {
        //
    }
    printk ("Entry: %x\n", elf_header->e_entry);

    //#breakpoint
    while(1){}
// ==============
*/

// Input authority
    InputAuthority.current_authority = AUTH_NO_GUI;

    // #debug
    //debug_print("I_x64ExecuteInitialProcess: [x64] Go to user mode! IRETQ\n");
    //printk     ("I_x64ExecuteInitialProcess: [x64] Go to user mode! IRETQ\n");

// The kernel has booted.
    has_booted = TRUE;

// Here is where the boot routine ends.
    system_state = SYSTEM_RUNNING;
    serial_printk("system_state = {%d}\n",SYSTEM_RUNNING);

// =============
// Fly!
// #important:
// This is an special scenario,
// Where we're gonna fly with the eflags = 0x3000,
// it means that the interrupts are disabled,
// and the init process will make a software interrupt
// to reenable the interrupts. 
// Softwre interrupts are not affecte by this flag, I guess.
// #bugbug
// This routine is very ugly and very gcc dependent.
// We deserve a better thing.
// We need to have the same stack in the TSS.
// ss, rsp, rflags, cs, rip;
// See:
// gva.h

// cpl
    if (t->cpl != RING3){
        panic ("I_x64ExecuteInitialProcess: cpl\n");
    }

// iopl (Weak protection)
    if (t->rflags_initial_iopl != 3){
        panic ("I_x64ExecuteInitialProcess: rflags_initial_iopl\n");
    }

    t->current_processor = LAPIC_INFO_BSP_INDEX;
    t->affinity_processor[0] = LAPIC_INFO_BSP_INDEX;
    t->affinity_processor[1] = LAPIC_INFO_BSP_INDEX;
    t->affinity_processor[2] = LAPIC_INFO_BSP_INDEX;
    t->affinity_processor[3] = LAPIC_INFO_BSP_INDEX;


//
// #test: Big quantum for the first ring 3 thread
//

    t->quantum = 1000;  // #ps: Beyond the max value

    printk ("GO!\n");
    PROGRESS(":: Go to ring3!\n");
    PROGRESS("\n");

//
// Changing session type
//

// #test
// Allowing the init process to print into the fg console.
// #ps: Maybe its not valid for all the cases.
// For example: Depending on the runlevel we can be in headless mode.
// #todo: Check runlevel
// ...

    console_set_session_type(fg_console, TTY_SESSION_TYPE_CONSOLE);

    //while(1){}

// Running normal thread in ring 3
    lapic_info[cpu_id].irql = IRQL_R3_THREAD_IS_RUNNING;

// Set the CPU core execution context to THREAD_CONTEXT
    lapic_info[cpu_id].core_execution_context = THREAD_CONTEXT;


// Entry point and ring3 stack.
// FLOWERTHREAD_ENTRYPOINT

    const unsigned long EntryPoint = (unsigned long) 0x0000000000201000;
    const unsigned long RING3_RSP  = (unsigned long) 0x00000000002FFFF0;

// rflags:
// 0x3002
// iopl 3. weak protection.
// Interrupts disabled for the first thread.
// This condition is valid for Init process.
// For the other processes we got to check the 
// 'spawn routine' and the 'return from interrupt routines'.

/*

// #ps
// This is the old method.
// It is fully working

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
        " pushq $0x3002   \n"  // Stack frame: RFLAGS
        " pushq $0x1B     \n"  // Stack frame: CS
        " pushq %%rax     \n"  // Stack frame: RIP
        " iretq           \n" :: "D"(EntryPoint), "S"(RING3_RSP) 
    );
*/

// The architecture‑specific worker in assembly.
// #ps
// This is an experimental method.
// See: x86_64.asm

    arch_enter_user_mode (
        (unsigned long) EntryPoint,
        (unsigned long) RING3_RSP
    );

// Paranoia
    PROGRESS("I_x64ExecuteInitialProcess: Fail\n");
       panic("I_x64ExecuteInitialProcess: Fail\n");
}

// Create the kernel process.
// It will create a process for two images:
// This is a ring0 process.
// This process has two images,
// KERNEL.BIN loaded by the boot loader and
// module 0 loaded by the kernel base.
// See: x64gva.h

int I_x64CreateKernelProcess(void)
{
    int Status=FALSE;
    unsigned long BasePriority = PRIORITY_MAX;
    unsigned long Priority     = PRIORITY_MAX;
    register int i=0;

    printk("I_x64CreateKernelProcess: <<<\n");

//
// Kernel process
//

// #todo
// Comment about the properties of this process.

// IN: 
// Desktop, Window
// base address, priority, ppid, name, iopl, page directory address.
// See: process.c
// KERNELIMAGE_VA

    ppid_t MyPPID = 0;

    TEKernelProcess = 
        (void *) create_process( 
                    NULL,  
                    (unsigned long) 0x30000000, 
                    BasePriority, 
                    (int) MyPPID,
                    kernel_process_default_name, 
                    RING0,   
                    (unsigned long ) gKernelPML4Address,
                    (unsigned long ) kernel_mm_data.pdpt0_va,
                    (unsigned long ) kernel_mm_data.pd0_va,
                    PERSONALITY_POSIX );

// Struct and struct validation.
    if ((void *) TEKernelProcess == NULL){
        printk("I_x64CreateKernelProcess: TEKernelProcess\n");
        return FALSE;
    }
    if (TEKernelProcess->used != TRUE || TEKernelProcess->magic != 1234){
        printk("I_x64CreateKernelProcess: TEKernelProcess validation\n");
        return FALSE;
    }

// pid
// #bugbug: Who gave this pid to this process?
// #warning
// It's because the kernel was the first
// process created. Then the pid is equal 0.
    if (TEKernelProcess->pid != GRAMADO_PID_KERNEL){
        printk ("I_x64CreateKernelProcess: pid\n");
        return FALSE;
    }

// Initialize the thread support for this process
    TEKernelProcess->flower = NULL;
    TEKernelProcess->extra = NULL;
    TEKernelProcess->threadListHead = NULL;
    TEKernelProcess->thread_count = 0;

// Security Access Token

    // user #todo

    // group of users
    TEKernelProcess->primary_token.gid = (gid_t) GID_DEFAULT;

// The kernel process is a system program
    TEKernelProcess->type = PROCESS_TYPE_SYSTEM;

    TEKernelProcess->base_priority = BasePriority;
    TEKernelProcess->priority = Priority;

//
// mm
//

// kernel_mm_data validation.

    if (kernel_mm_data.used != TRUE || kernel_mm_data.magic != 1234)
    {
        printk ("I_x64CreateKernelProcess: kernel_mm_data validation\n");
        return FALSE;
    }

    TEKernelProcess->pml4_VA = kernel_mm_data.pml4_va;
    TEKernelProcess->pml4_PA = kernel_mm_data.pml4_pa; 

    TEKernelProcess->pdpt0_VA = kernel_mm_data.pdpt0_va;
    TEKernelProcess->pdpt0_PA = kernel_mm_data.pdpt0_pa; 

    TEKernelProcess->pd0_VA = kernel_mm_data.pd0_va;
    TEKernelProcess->pd0_PA = kernel_mm_data.pd0_pa; 


// cwd
    fs_initialize_process_cwd ( TEKernelProcess->pid, "/" ); 

// ...

    return TRUE;
}

// #suspended
// Create a ring0 thread.
// It belongs to the kernel process.
static int I_x64CreateTID0(void)
{
/*
    //debug_print ("I_x64CreateTID0:\n");

// Thread
// This is the flower thread of the window server module.
// See: create.c, thread.h.

    tid0_thread = (void *) create_tid0();

    if ( (void *) tid0_thread == NULL ){
        printk ("I_x64CreateTID0: tid0_thread\n");
        return FALSE;
    }

    if ( tid0_thread->used != TRUE || 
         tid0_thread->magic != 1234 )
    {
        printk ("I_x64CreateTID0: tid0_thread validation\n");
        return FALSE;
    }

// tid
    if ( tid0_thread->tid != TID0_TID ){
        printk ("I_x64CreateTID0: TID0_TID");
        return FALSE;
    }

// owner pid
    if ( tid0_thread->ownerPID != GRAMADO_PID_KERNEL ){
        printk ("I_x64CreateTID0: GRAMADO_PID_KERNEL");
        return FALSE;
    }

// Memory

    tid0_thread->pml4_VA  = TEKernelProcess->pml4_VA;
    tid0_thread->pml4_PA  = TEKernelProcess->pml4_PA;

    tid0_thread->pdpt0_VA = TEKernelProcess->pdpt0_VA;
    tid0_thread->pdpt0_PA = TEKernelProcess->pdpt0_PA;

    tid0_thread->pd0_VA   = TEKernelProcess->pd0_VA;
    tid0_thread->pd0_PA   = TEKernelProcess->pd0_PA;

//
// tss
//

// #bugbug 
// #todo
    
    // tid0_thread->tss = current_tss;

// Priority

    set_thread_priority( 
        (struct thread_d *) tid0_thread, 
        PRIORITY_MAX );

// #importante
// Sinalizando que ainda não podemos usar as rotinas que dependam
// de que o dead thread collector esteja funcionando.
// Esse status só muda quando a thread rodar.

    dead_thread_collector_status = FALSE;

// Idle thread
// For now,
// the flower thread of the window server will be our idle thread.
// But it is not actually a idle routine, 
// it is a standard server code.

    ____IDLE = (struct thread_d *) tid0_thread;
    UPProcessorBlock.IdleThread = (struct thread_d *) ____IDLE;

    //if ( UPProcessorBlock.IdleThread != ____IDLE)
    //   x_panic("here");


// ??
// This is the flower thread of the kernel process.
// OK, the loadable tharead that belongs to the ws is
// the kernel process's flower thread. :)

    if ((void*)TEKernelProcess != NULL)
    {
        TEKernelProcess->flower = (struct thread_d *) ____IDLE;
    }

*/
    return TRUE;
}

// ==============================
// I_initKernelComponents:
// ::(5)(3)
// Phases 1.
// Called in the initialization phase 0.
// Called by I_x64_initialize() in x64init.c
// OUT: TRUE if it is ok.
// + Initialize globals.
// + Initialize device manager.
// + Initialize hal components.
// + Initialize storage manager.
// + Initialize filesystem support.

static int I_initKernelComponents(void)
{
    int Status = FALSE;

    //PROGRESS("I_initKernelComponents:\n");

// Check kernel phase.
    if (Initialization.current_phase != 1){
        printk ("I_initKernelComponents: Initialization phase is Not 1.\n");
        return FALSE;
    }

// Initialize with zero the values of 
// current process and current thread for the BSP core.

    const int lapic_info_id = 0;  // BSP
    const int CurrentPID = 0;
    const int CurrentTID = 0;
    set_current_process(CurrentPID, lapic_info_id);
    SetCurrentTID(CurrentTID, lapic_info_id);

// Create the device list for all the devices
// in our system, including the hal stuff i guess.
    devInitialize();

// libk/ module.
// + Initialize srtuctures for the stadard streams.
// + It uses the global file table.
// + It also makes the early initialization of the consoles.
    Status = (int) libk_initialize();
    if (Status != TRUE){
        x_panic("on libk_initialize()\n");
    }

// The kernel request
// See: request.c
    clearDeferredKernelRequest();

// Screen
// Now we can print strings in the screen.
// Reinitializing ... 
// see: bldisp.c
    bldispScreenInit();

// Initialize system HAL
    Status = halInitialize();
    if (Status != TRUE){
        printk("I_initKernelComponents: on halInitialize()\n");
        return FALSE;
    }

// Initializat PCI interface
    init_pci();

// Initialize storage support
// Disk, volume, MBR ...
// see: storage.c

    Status = storageInitialize();
    if (Status != TRUE){
       printk("I_initKernelComponents: on storageInitialize()\n");
       return FALSE;
    }

// Initialize file system support.
// see: fs.c
    fsInitialize();

    // printk("I_initKernelComponents: done\n");

// OK. Return to the main initialization routine in x64init.c.
    return TRUE;

// ====================
// Fail. Return to the main initialization routine in x64init.c

//fail1:
    // If we already have printk verbose.
fail0:
    debug_print ("I_initKernelComponents: fail\n");
    return FALSE;
}

//================================
// ::(2)(?)
int I_x64_initialize(void)
{
// Called by sinitInitialize().

    int Status = FALSE;

// -------------------------------
// Phase counter: 
// Starting phase 0.
// We already did that before in kmain().
    Initialization.current_phase = 0;

    // The first ring3 process.
    // Ainda não configuramos qual será o primeiro processo
    // a rodar em user mode.
    InitialProcessInitialized = FALSE;

// Obs: 
// O video já foi inicializado em main.c.
// Isso atualiza a estrutura de console do console atual.
// #bugbug: 
// A inicialização não funciona, pois os elementos das estruturas
// não guardam os valores corretamente.
// Talvez está escrevendo em lugar inapropriado.
// #test: 
// Mudamos isso para o momento em que inicializamos os consoles.
 
    // #debug
    //debug_print ("I_x64main:\n");
    //printk ("I_x64main:\n");

// System State
    if (system_state != SYSTEM_BOOTING){
        debug_print ("I_x64_initialize: system_state\n");
        //x_panic   ("I_x64_initialize: system_state\n");
        return FALSE;
    }

// System Arch
    if (current_arch != CURRENT_ARCH_X86_64){
        debug_print ("I_x64_initialize: current_arch fail\n");
        //x_panic   ("I_x64_initialize: current_arch fail\n");
        return FALSE;
    }


// ================================
// sse support.
    //PROGRESS("::(2)(?)\n"); 
    //debug_print ("I_x64_initialize: [TODO] SSE support\n");
    // x86_sse_init();

// ===================================
// I_init
// Calling the main initialization routine.
// Antes de tudo: 
// CLI, Video, runtime.
// ## BUGBUG ##
// As mensagens do abort podem não funcionarem nesse caso.
// AINDA NÃO INICIALIZAMOS O RECURSO DE MENSAGENS.
// Essa rotina só pode ser chamada 
// durante essa fase da inicialização.
// See: sysinit.c

    //PROGRESS("::(2)(?)\n"); 
    if (Initialization.current_phase != 0){
        debug_print ("I_x64_initialize: Initialization phase is NOT 0.\n");
        return FALSE;
    }

// -------------------------------
// Starting phase 1.
    //PROGRESS(":: Call\n"); 
    Initialization.current_phase = 1;


// The main virtual addresses for all the user processes.
// All the user processes have the same virtual address.
    vaList[MM_COMPONENT_USERPROCESS_BASE_VA] = 
        (unsigned long) FLOWERTHREAD_BASE;
    vaList[MM_COMPONENT_USERPROCESS_ENTRYPOINT_VA] = 
        (unsigned long) FLOWERTHREAD_ENTRYPOINT;
    vaList[MM_COMPONENT_USERPROCESS_STACK_VA] = 
        (unsigned long) FLOWERTHREAD_STACK;

// -------------------------------
// Initialize a lot of kernel components
// + Initialize globals.
// + Initialize device manager.
// + Initialize hal components.
// + Initialize storage manager.
// + Initialize filesystem support.

    // #debug
    PROGRESS("Calling I_initKernelComponents\n"); 

    Status = (int) I_initKernelComponents(); 
    if (Status != TRUE){
        printk("I_x64_initialize: on I_initKernelComponents\n");
        return FALSE;
    }

// -------------------------------
// Starting phase 2.
    Initialization.current_phase = 2;


// ==========================
// microkernel components:
// scheduler, process, thread (intake)

    // #debug
    PROGRESS("Calling keInitializeIntake\n"); 
    printk("I_x64_initialize: Calling keInitializeIntake\n");

    Status = keInitializeIntake();
    if (Status != TRUE){
        printk ("I_x64_initialize: keInitializeIntake fail\n");
        return FALSE;
    }
    //PROGRESS("keInitializeIntake ok\n"); 


// -------------------------------
// Starting phase 3
    Initialization.current_phase = 3;

// ================================
// [KERNEL PROCESS] :: Creating kernel process.
// Local
// It loads the window server's image and create
// a process structure to handle the kernel base and the
// window server's flower thread.

    // #debug
    //PROGRESS("Calling I_x64CreateKernelProcess  [OLD]\n"); 

/*
    //PROGRESS("Create kernel process\n"); 
    Status = I_x64CreateKernelProcess();
    if (Status != TRUE){
        debug_print ("Couldn't create the Kernel process\n");
        return FALSE;
    }
*/

// ================================
// [INIT PROCESS] :: Create the first ring3 process.
// INIT.BIN.

    // #debug
    //PROGRESS("Calling I_x64CreateInitialProcess [OLD]\n"); 

/*
    //PROGRESS("Create init process\n"); 
    Status = I_x64CreateInitialProcess();
    if (Status != TRUE){
        debug_print ("Couldn't create the Initial process\n");
        return FALSE;
    }
*/

    return TRUE;

// ================================
// The routine failed

fail:
    // Nothing
    //debug_print("I_x64main: Fail\n"); 
fail0:
    debug_print ("I_x64_initialize: fail\n");
    return FALSE;
}

/*
// ==============================
// ::(2)
void I_x64InitializeKernel(int arch_type)
{
// We don't have any print support yet.

    //#hack
    // current_arch = CURRENT_ARCH_X86_64;
// see:
// kernel/init.c
    I_kmain(arch_type);
}
*/


// -----------------------------------------------------------
// Top-level kernel initialization routine.
// ke subsystem.
// Created by Fred Nora.

// ke for execution unit?
// The code already contains that core, but it also currently owns a non-trivial amount 
// of display and graphics bootstrap work. That extra work is the main reason KE feels 
// a bit broader than a pure execution unit right now.

// hummm now i got it ... the execution engine lives in the ke/ folder ... 
// but the sinitInitialize() routine is calling workers outside the ke/ folder.

// The execution engine (the real KE core) lives inside the ke/ folder: 
// processes, threads, dispatcher, scheduler, task-switch, etc.

// The clean entry point for that core is keInitializeIntake().
// The sinitInitialize() routine, however, is currently acting as a broader orchestration function. 
// In phases 0 and 2 it is calling workers that live outside the pure execution-engine territory 
// (display initialization, graphics infrastructure/gre, windowing/wink, font, background, display-server registration, etc.).



struct sinit_info_d SInitInfo;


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
// + [1:3:0] sinitInitialize(0)
// + [1:3:1] sinitInitialize(1)
// + [1:3:2] sinitInitialize(2)

int sinitInitialize(int phase)
{
// Called by I_initialize_kernel() in kmain.c.

    int Status=FALSE;

    // Phase 0: 
    // Architecture independent.
    // >> Debug and display support.
    if (phase == 0){

        // serial_printk("phase %d\n",phase);

        SInitInfo.initialized = FALSE;
        SInitInfo.processes_created = 0;
        SInitInfo.threads_created = 0;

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
        //PROGRESS("sinitInitialize: phase 2\n");
        //printk("sinitInitialize:  phase 2\n");
        //#debug
        //while(1){}

        // Clear the screen again
        wink_initialize_background();

        // ==========================
        // Network support.
        // ?? At this moment we already initialized the e1000 driver.
        // See: network.c
        // networkInit();

        SInitInfo.initialized = TRUE;

        goto InitializeEnd;

    // Wrong phase number
    } else {
        serial_printk("phase %d: Wrong phase number\n",phase);
        goto fail;
    };

InitializeEnd:
    return TRUE;
fail:
    debug_print("sinitInitialize: fail\n");
    return FALSE;
}

