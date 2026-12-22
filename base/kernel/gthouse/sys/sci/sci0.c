// sci0.c - Interrupt 0x80
// (System Call Interface).
// System Service Dispatcher.
// Handlers for the system interrupts.
// Created by Fred Nora

#include <kernel.h>

// static unsigned long __default_syscall_counter=0;

//
// == private functions: prototypes =============
//

static void __servicePutChar(int c, int console_number);
static void __service897(void);
static void __invalidate_surface_rectangle(void);

static void __setup_surface_rectangle(
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height );

// =============================

// __servicePutChar:
// Put char into the fg console.
// Local worker.
static void __servicePutChar(int c, int console_number)
{
    if (c<0)
        return;
// 0~3
    if (console_number < 0){
        return;
    }
    if (console_number > 3){
        return;
    }
    console_putchar((int) c, console_number);
}

// 897
// Set up and draw the main surface for a thread.
// #test
static void __service897(void)
{
    struct thread_d *myThread;

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

    tid_t CurrentTID = 
        (tid_t) lapic_info[lapic_info_id].current_tid;

    struct rect_d r;
    unsigned int _Color=0;
    int Draw = TRUE;

// Current thread
// This routine only can be called by the 
// init process. Its tid is INIT_TID.
    if ( CurrentTID < 0 || CurrentTID >= THREAD_COUNT_MAX )
    {
        return;
    }
    if (CurrentTID != INIT_TID){
        return;
    }

    _Color = (unsigned int) (COLOR_GREEN + 0);

// Setup rectangle
    r.left = 0;
    r.top = 0;
    r.width = 24;
    r.height = 24;
    r.dirty = FALSE; 
    r.used = TRUE;
    r.magic = 1234;

//  Thread
    myThread = (struct thread_d *) threadList[ CurrentTID ];
    if ((void*) myThread == NULL)
        return;
    if (myThread->used != TRUE)
        return;
    if (myThread->magic != 1234)
        return;

// Setup surface rectangle. 
    myThread->surface_rect = (struct rect_d *) &r;

// Paint
// Invalidate means that the rectangle need to be flushed
// into the framebuffer.
// If the rectangle is dirty, so it needs to be flushed into 
// the framebuffer.
// When we draw a window it needs to be invalidated.

    if (Draw == TRUE){
        // l,t,w,h,color,rop falgs.
        backbuffer_draw_rectangle( 
            r.left, r.top, r.width, r.height, _Color, 0 );
        r.dirty = TRUE;
    }
}

static void __setup_surface_rectangle(
    unsigned long left,
    unsigned long top,
    unsigned long width,
    unsigned long height )
{
    struct thread_d *t;

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

    tid_t CurrentTID = 
        (tid_t) lapic_info[lapic_info_id].current_tid;

    struct rect_d *r;

/*
// dc: Clippint
    unsigned long deviceWidth  = (unsigned long) screenGetWidth();
    unsigned long deviceHeight = (unsigned long) screenGetHeight();
    if ( deviceWidth == 0 || deviceHeight == 0 ){
        debug_print ("__setup_surface_rectangle: [PANIC] w h\n");
        panic       ("__setup_surface_rectangle: [PANIC] w h\n");
    }
*/

    if ( CurrentTID<0 || CurrentTID >= THREAD_COUNT_MAX ){
        return;
    }

// Thread
    t = (struct thread_d *) threadList[ CurrentTID ];
    if ((void*) t == NULL){
        return;
    }
    if (t->magic != 1234){
        return;
    }

// Rect
    r = t->surface_rect;
    if ((void*) r == NULL){
        return;
    }
    if (r->magic != 1234){
        return;
    }

// Rect data
    r->left   = (left   & 0xFFFF);
    r->top    = (top    & 0xFFFF);
    r->width  = (width  & 0xFFFF);
    r->height = (height & 0xFFFF);
    r->dirty = FALSE;
}

// 893 - Invalidate the thread's surface rectangle.
static void __invalidate_surface_rectangle(void)
{
    struct thread_d *t;

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

    tid_t CurrentTID = 
        (tid_t) lapic_info[lapic_info_id].current_tid;

    struct rect_d *r;

    if ( CurrentTID<0 || CurrentTID >= THREAD_COUNT_MAX ){
        return;
    }

// Thread
    t = (struct thread_d *) threadList[ CurrentTID ];
    if ((void*) t == NULL){
        return;
    }
    if (t->magic != 1234){
        return;
    }

// Rect
    r = t->surface_rect;
    if ((void*) r == NULL){
        return;
    }
    if (r->magic != 1234){
        return;
    }

// Rect data
    r->dirty = TRUE;
}

// =====================================================

// #ps:
// Duplicate entries:
// Services 38-41 (hostname/username) appear at both 38-41 AND 801-804
// Services 260-261 (sys_read/write) appear at multiple locations

// This routine was called by the interrupt handler in x64sc.c.
// Getting requests from ring3 applications via systemcalls.
// :: Services in kernel.


// Level 0 interface
void *sci0 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 )
{
// #ps: It uses the prefix sys_xxxx()

// Thread
    struct thread_d *t;  // thread
    tid_t CurrentTID = -1;

// Process
    struct te_d *p;      // thread environment
    pid_t CurrentPID = -1;

// Pointer for cgroup
    struct cgroup_d *cg;

// Message buffer
    unsigned long *message_address = (unsigned long *) arg2;
    unsigned long *a2 = (unsigned long*) arg2;
    unsigned long *a3 = (unsigned long*) arg3;
    unsigned long *a4 = (unsigned long*) arg4;
	
	int int_retval = 0;

    // Global counter for syscalls
    g_profiler_ints_syscall_counter++;

// ---------------------------------

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP

// The current thread for this core
    CurrentTID = (tid_t) lapic_info[lapic_info_id].current_tid;

// Thread
    if ( CurrentTID<0 || CurrentTID >= THREAD_COUNT_MAX )
    { 
        return NULL;
    }
    t = (struct thread_d *) threadList[ CurrentTID ];
    if ((void*) t == NULL)
        return NULL;
    if (t->magic != 1234)
        return NULL;
    // Increment stime.
    // see: x64cont.c
    t->transition_counter.to_supervisor++;
    // Antecipando, ja que fica dificil
    // fazer isso na saida por enquanto.
    t->transition_counter.to_user++;
// ---------------------------------

// The thread is running in the ring0 phase
// after the isr request.
// #todo:
// We need to work on the return value for all the 
// calls in order toreset this flag.
// (we're not using a syscall table for now)

    // t->flags |= TF_IN_SYSCALL;

    // #debug
    //debug_print("sc0:\n");
    //printk("sc0:\n");


// Profiling in the process structure.

// Permission

// Process
    CurrentPID = (pid_t) get_current_pid();
    if (CurrentPID<0 || CurrentPID >= PROCESS_COUNT_MAX){
        panic("sci0: CurrentPID\n");
    }
    p = (struct te_d *) teList[CurrentPID];
    if ((void*) p == NULL){
        debug_print("sci0: p\n");
        panic("sci0: p\n");
    }
    if ( p->used != TRUE || p->magic != 1234 ){
        debug_print("sci0: p validation\n");
        panic("sci0: p validation\n");
    }

// Environment subsystem
    if ( p->personality != PERSONALITY_POSIX &&
         p->personality != PERSONALITY_GRAMADO )
    {
        panic("sci0: Personality\n");
    }


// Counting ...
    p->syscalls_counter++;

//
// Switch
//

// 0
    if (number == SCI0_NULL)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;
        return NULL;
    }

// 1 (i/o) Essa rotina pode ser usada por 
// um driver em user mode.
// #todo: This operation needs permition.
// #todo: Return value.
// IN: buffer address and lba address.
    if (number == SCI0_READ_LBA)
    {
        // #todo
        // We need a valid disk id.
        // For now we are using a fake disk id.

        storage_read_sector( 
            (int) 0,               // fake disk id. #bugbug
            (unsigned long) arg2,   
            (unsigned long) arg3 ); 

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 2 (i/o) Essa rotina pode ser usada por 
// um driver em user mode.
// #todo: This operation needs permition.
// #todo: Return value.
// IN: buffer address and lba address.
    if (number == SCI0_WRITE_LBA)
    {
        // #todo
        // We need a valid disk id.
        // For now we are using a fake disk id.
 
        storage_write_sector(
            (int) 0,               // fake disk id. #bugbug 
            (unsigned long) arg2, 
            (unsigned long) arg3 );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 3 
// Carregar um arquivo do disco para a memória.
// See: fs/fs.c
// IN: name, flags, mode
    if (number == SCI0_READ_FILE)
    {
        //if ( (void*) a2 == NULL )
           //return NULL;
        return (void *) sys_read_file_from_disk ( 
                            (char *) a2, 
                            (int)    arg3, 
                            (mode_t) arg4 ); 
    }

// 4 
// Save file.
// See: fs/fs.c
// IN: name, size in sectors, size in bytes, adress, flag.
    if (number == SCI0_WRITE_FILE)
    {
        sys_write_file_to_disk ( 
            (char *)        message_address[0],
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (char *)        message_address[3],
            (char)          message_address[4] );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 5
// See: sys.c 
    if (number == SCI0_SYS_VSYNC)
    {
        sys_vsync();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 6 - Put pixel
// Coloca um pixel no backbuffer.
// Isso pode ser usado por um servidor. 
// cor, x, y, rop_flags.
// todo: chamar kgws_backbuffer_putpixel
    if (number == SCI0_BUFFER_PUTPIXEL)
    {
        backbuffer_putpixel ( 
            (unsigned long) a2,  // color
            (unsigned long) a3,  // x
            (unsigned long) a4,  // y
            0 );                 // rop_flags

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 7 - SCI0_BUFFER_DRAWCHAR

// 8 
// #todo: #bugbug: 
// Aqui precisamos de mais parâmetros.
    if (number == SCI0_BUFFER_DRAWLINE)
    {
        backbuffer_draw_horizontal_line ( 
            (unsigned long) a2, 
            (unsigned long) a3, 
            (unsigned long) a4, 
            COLOR_WHITE,
            0 );   // rop_flags

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 9 - Draw a rectangle into the backbuffer.
// This is the esrvice called by the display server.
// Any process can call this service?
// SCI_BUFFER_DRAWRECT
// see: rect.c
// #todo:
// Let create some better services for the display server in ring 0,
// for performance reasons. Maybe inside a kernel module, not inside
// the kernel image.
    if (number == SCI0_BUFFER_DRAWRECT)
    {
        // debug_print("sci0: [9]\n");
        // IN: l,t,w,h,color,rop flags.
        backbuffer_draw_rectangle ( 
            (unsigned long) message_address[0], 
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (unsigned long) message_address[3],
            (unsigned int)  message_address[4],
            (unsigned long) message_address[5] );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 10 =  Refresh rectangle
// Region?
// debug_print("sci0: [10]\n");
// IN: l,t,w,h
    if (number == 10)
    {
        refresh_rectangle ( 
            (unsigned long) message_address[0], 
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (unsigned long) message_address[3] ); 

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;
        return NULL;
    }

// 11: 
// Schedule to flush the backbuffer into the LFB
// using kernel services.
// #todo: We can do it right here.
    if (number == SCI0_REFRESHSCREEN)
    {
        //invalidate_screen();
        refresh_screen();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 12 - fsync
    if (number == 12)
    {
        int rv_fsync_int = (int) sys_fsync(arg2);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void*) (rv_fsync_int & 0xFFFFFFFF);
    }

// 13 - fdatasync
    if (number == 13)
    {
        // int rv_fsync_int = (int) sys_fdatasync(arg2);
        // return (void*) (rv_fsync_int & 0xFFFFFFFF);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 14, 15 - free

// 16 - sys_open()
// see: fs.c
// IN: pathname, flags, mode
// OUT: fd
    if (number == SCI0_SYS_OPEN)
    {
        debug_print("sci0: SCI0_SYS_OPEN\n");
        return (void *) sys_open ( 
                                (const char *) arg2, 
                                (int)          arg3, 
                                (mode_t)       arg4 ); 
    }

// 17 - sys_close()
// see: fs.c
// IN: fd
    if (number == SCI0_SYS_CLOSE)
    {
        debug_print ("sci0: SCI0_SYS_CLOSE\n");
        return (void *) sys_close((int) arg2);
    }

// 18 - sys_read()
// IN: ?
// See: sys.c
    if (number == SCI0_SYS_READ)
    {
        return (void *) sys_read ( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 ); 
    }

// 19 - sys_write()
// IN: ?
// See: sys.c
    if (number == SCI0_SYS_WRITE)
    {
        return (void *) sys_write ( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 );  
    }

// == + ==================================================

// Reserved: 20~23 - Buffers support 
// Reserved: 24~28 - Surface support 
// Reserved: 29 - String stuff
// Reserved: 30,31,32 - Putpixel?
// Reserved: 33 - free number

// 34: Setup cursor position for the current virtual console
    if (number == SCI0_WINK_SET_CURSOR)
    {
        wink_set_cursor((unsigned long) arg2, (unsigned long) arg3);
        
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 35 - free number
// 36 - free number
// 37 - free number

// 38 - get host name
// see: kunistd.c
    if (number == SCI0_GETHOSTNAME){
        return (void *) sys_gethostname((char *) arg2);
    }
// 39 - set host name 
// see: kunistd.c
    if (number == SCI0_SETHOSTNAME)
    {
        // #todo: lenght
        // IN: name. lenght.
        return (void *) sys_sethostname((const char *) arg2,0);
    }

// 40 - get user name 
    if (number == SCI0_GETUSERNAME){
        return (void *) sys_getusername((const char *) arg2);
    }
// 41 - Set user name 
    if (number == SCI0_SETUSERNAME){
        return (void *) sys_setusername((const char *) arg2);
    }

// 42 - free

// 43 - Create an empty file
// See: fs.c
    if (number == SCI0_CREATE_EMPTY_FILE)
    {
        if ((void*) arg2 == NULL)
            return NULL;
        return (void *) sys_create_empty_file((const char *) arg2);
    }


// 44 - Create an empty directory
// See: fs.c
    if (number == SCI0_CREATE_EMPTY_DIRECTORY)
    {
        if ((void*) arg2 == NULL)
            return NULL;
        return (void *) sys_create_empty_directory((const char *) arg2);
    }

    // ...

// 46 - Setup who will be the system shell wproxy. The taskbar.
    if (number == 46){
        return (void*) wproxy_set_shell( (tid_t) CurrentTID );
    }

// 47 - Create wproxy support
// Create a wproxy.
// The wproxy holds the pointer to the tid.
// But the thread do not have a pointer for this wproxy.
    if (number == 47)
    {
        unsigned int wproxy_Color = 
            (unsigned int) (message_address[4] & 0xFFFFFF); 
        
        // Create a wproxy.
        // #ps: Not associated with a thread
        window_create0 (
            (tid_t) CurrentTID,
            (unsigned long) message_address[0],
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (unsigned long) message_address[3],
            (unsigned int) wproxy_Color 
        );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 48 - Change parameters for the wproxy associated with the thread.
// Update the parameters for the wproxy associated with this thread.
    if (number == 48)
    {
        // Update the values for wproxy given the owner's tid
        window_set_parameters_given_tid(
            (tid_t) (message_address[0] & 0xFFFFFFFF),   // tid
            (unsigned long) message_address[1],  // l
            (unsigned long) message_address[2],  // t
            (unsigned long) message_address[3],  // w
            (unsigned long) message_address[4],  // h
            (unsigned long) message_address[5],  // ca_l
            (unsigned long) message_address[6],  // ca_t
            (unsigned long) message_address[7],  // ca_w
            (unsigned long) message_address[8]   // ca_h
        );
 
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 49 - Show system info
// See: sys.c
    if (number == SCI0_SHOW_SYSTEM_INFO)
    {
        sys_show_system_info((int) arg2);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 50

// 51
// Set fullscreen exclusive mode
    if (number == 51)
    {
        InputBrokerInfo.fullscreen_exclusive = TRUE;

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// Slab allocator for shared memory
// See: paging
    if (number == 55)
    {
        // Get a 2MB user mode shared region
        return (void*) get_2mb_user_heap_page();
    }

// ...

// 65 - Put a char in the current virtual console
// IN: ch, console id.
    if (number == SCI0_KGWS_PUTCHAR)
    {
        __servicePutChar((int) arg2, (int) arg3);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// What is the number for SCI0_EXIT?
// Marcamos no processo nossa intenção de fechar.
// Marcamos na thread flower nossa intenção de fechar.
// #todo: as outras threads do processo.
// see: sched.c
    if (number == SCI0_EXIT)
    {
        debug_print("sci0: SCI0_EXIT\n");
        //p->exit_in_progress = TRUE;
        
        // Quando o scheduler passar por ela,
        // vai pular ela e marca-la como zombie.
        if ((void*) p->flower != NULL)
        {
            if (p->flower->magic == 1234)
            {
                p->flower->Deferred.exit_in_progress = TRUE;
                p->exit_in_progress = TRUE;
            }
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 70 - Exit. (Again)
// Atende a funcao exit() da libc. 
// Criaremos um 'request' que sera atendido somente quando 
// houver uma interrupcao de timer. 
// Enquanto isso a thread deve esperar em um loop.
// #bugbug: Pode haver sobreposicao de requests?
// Assincrono.
// IN: ??
// #todo: 
// Criar um wrapper em sys.c ou exit.c
// See: request.c
// Request number 12. (Exit thread)
// #todo: 
// See at the beginning of this routine.

/*
// 70 - Exit a thread
    if (number == SCI0_EXIT)
    {
        panic("sci0: SCI_EXIT\n");
        return NULL;
    }
*/

// 71 - sys_fork()
// See: sys.c
    if (number == SCI0_FORK)
    {
        debug_print("sci0: [71] fork()\n");
        return (void *) sys_fork();
    }

// 72
// See: sys.c
// It creates a thread that's in INITIALIZED state.
// Another syscall has to put it in STANDBY.
// See: sys.c
// IN:
// cg (cgroup), initial rip, initial stack, ppid, name
// #todo: Is it a ring 3 stack address?

// 72 - Create thread
    if (number == SCI0_SYS_CREATE_THREAD)
    {
        serial_printk("sci0: [72] Create thread\n");
        return (void *) sys_create_thread (
                            THREAD_TYPE_NORMAL,    // type
                            NULL,                  // cg
                            arg2,                  // initial rip
                            arg3,                  // initial stack
                            (pid_t) CurrentPID,    // ppid
                            (char *) a4 );         // name
    }

// 73
// See: sys.c
// Cria um processo e coloca a thread primária pra rodar.
// #bugbug: 
// Na inicializacao do kernel, nos criamos um processo
// usando create_process. Mas nesse momento estavamos usando
// o diretorio de paginas do kernel e os registradores de segmento
// pertenciam ao kernel.
// Nessa tentativa de criarmos um processo usando create_process
// as coisas estao um pouco diferentes ... provavelmente
// estamos usando o diretorio de paginas do processo e os
// registradores de segmento podem estar em ring3.
// ?? Talvez poderiamos criar um request, da mesma maneira 
// que fazemos com a criaçao de threads e o spawn.
// #todo
// Aqui no kernel, precisamos criar mais rotinas de suporte
// a criacao de processos.
// Temos poucas opçoes e tudo esta meio fora de ordem ainda.
// syscall: 
// arg2 = name
// arg3 = process priority
// arg4 = nothing

// 73 - Create process
    if (number == SCI0_SYS_CREATE_PROCESS)
    {
        serial_printk("sci0: [73] Create process\n");
        return (void *) sys_create_process ( 
                            NULL,                  // cgroup
                            (unsigned long) 0,     // Reserved
                            (unsigned long) arg3,  // priority
                            CurrentPID,            // ppid
                            (char *) a2,           // name
                            (unsigned long) RING3 );  // iopl 
    }

// Reserved 74~79

// 80 - Show current process info
// #todo: Mostrar em uma janela própria.
// #todo: Devemos chamar uma função que 
// mostre informações apenas do processo atual. 
    if (number == SCI0_CURRENTPROCESSINFO)
    {
        show_currentprocess_info();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 81: Get parent process id.
// See: sys.c
    if (number == SCI0_GETPPID){ 
        return (void *) sys_getppid();
    }

// 82 - Show information about all the processes
    if (number == 82){
        show_process_information();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 83
// Suporte a chamada da libc waitpid(...).
// schedi.c
// #todo.
// TID, PID 
// TID eh a thread atual.
// PID veio via argumento.
// IN: pid, status, option
// #todo: Change the name to sys_xxxx

// 83 - Wait for PID
    if (number == SCI0_WAIT4PID)
    { 
        debug_print("sci0: [FIXME] SCI0_WAIT4PID\n");
        return (void *) do_waitpid ( 
                            (pid_t) arg2, 
                            (int *) arg3, 
                            (int)   arg4 );
                
       //block_for_a_reason ( (int) CurrentTID, (int) arg2 ); //suspenso
    }

// 84 - 
// #test: Implementing a join_thread(tid) syscall.
// This is a work in progress
    if (number == 84)
    {
        printk("84: join thread\n");
        if ((void*) p->flower != NULL)
        {
            if (p->flower->magic == 1234)
            {
                p->flower->wait4tid = (tid_t) arg2;
                p->flower->wait4tid_pending = TRUE;
            }
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL; 
    }

// 85 - Get current process ID
    if (number == SCI0_GETPID){
        return (void *) get_current_pid();
   }

// 86 - free

// 87 - Get current thread id
    if (number == 87){
        return (void*) CurrentTID;
    }

// Testa se o processo é válido
// se for valido retorna 1234
// 88 - Testing process validation?
    if (number == 88){
        return (void *) processTesting(arg2);
    }

// 89 - free

// ------------------
// 90~99 Reserved for thread support

// 94 - Start thread
// #bugbug
// Why the user has a ponter to the ring0 thread structure?
// REAL (coloca a thread em standby para executar pela primeira vez.)
    if (number == SCI0_STARTTHREAD)
    {
        if ((void*) arg2 == NULL)
            return NULL;
        debug_print("sci0: SCI0_STARTTHREAD\n");
        return (void *) core_start_thread((struct thread_d *) arg2);
    }

// ------------------

// 100~109: free

// 110 - Reboot
// IN: flags.
// see: sys.c
    int reb_ret=-1;
    if (number == SCI0_SYS_REBOOT)
    {
        debug_print("sci0: SCI0_SYS_REBOOT\n");
        reb_ret = (int) sys_reboot(0);
        return (void *) (reb_ret & 0xFFFFFFFF);
    }

// 111 - Get system message
// Get the next system message
// IN: User buffer for message elements
// See: msg.c
    if (number == SCI0_SYS_GET_MESSAGE){
        return (void *) sys_get_message( (unsigned long) &message_address[0] );
    }

// 112 - Post message to tid - (Asynchronous)
// See: msg.c
// IN: tid, message buffer address.
    if (number == SCI0_SYS_POST_MESSAGE_TO_TID)
    {
        return (void *) sys_post_message_to_tid( 
                            (int) arg2, 
                            (unsigned long) arg3 );
    }

// Reserved (113~117)


// ============================================================
// Service 118: sys_network_push_packet
// ------------------------------------------------------------
// Perspective: Ring 3 (user process)
// This syscall allows a user process to *push* data into the
// kernel's network receive buffer. 
// Normally, packets are pushed by the NIC/UDP handler, but this
// syscall is useful for testing and injecting data directly
// into the queue from user space.
// ------------------------------------------------------------
// IN: user buffer, buffer lenght.
    if (number == 118){
        return (void*) sys_network_push_packet ( 
                           (unsigned long) &message_address[0], 
                           (int) arg3 );
    }


// ============================================================
// Service 119: sys_network_pop_packet
// ------------------------------------------------------------
// Perspective: Ring 3 (user process)
// This syscall allows a user process to *pop* (dequeue) data
// from the kernel's network receive buffer.
// This is the normal consumer path: packets that were enqueued
// by the UDP handler (or by sys_network_push_packet for testing)
// can be fetched by the process here.
// ------------------------------------------------------------
// IN: user buffer, buffer lenght.
    if (number == 119){
        return (void*) sys_network_pop_packet ( 
                           (unsigned long) &message_address[0], 
                           (int) arg3 );
    }


// 120 - Get a message given the index.
// With restart support.
    if (number == SCI0_SYS_GET_MESSAGE2)
    {
        return (void *) sys_get_message2( 
                (unsigned long) &message_address[0], arg3, arg4 );
    }

// 121 - sys_sigaction
// see: ksignal.c
    if (number == 121){
        debug_print("sci0: [121] sys_sigaction not implemented\n");
        //return (void*) sys_sigaction();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 122 - sys_signal
// see: ksignal.c
// IN: signal number, handler, restorer
    if (number == 122){
        return (void*) sys_signal(arg2, arg3, arg4);
    }

// 123 - free

// 124 - Defered system procedure call.
// #todo: 
// Precisamos armazenasr os argumentos em algum lugar.
// #bugbug: Precisamos criar um request.
    if (number == 124)
    {
        kernel_request = KR_DEFERED_SYSTEMPROCEDURE;

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 125 - free

// 126 - i/o port in, via ring syscall.
// Permitindo que drivers e servidores em usermode acessem as portas.
// #todo: This operation needs permition?
// #bugbug
// #todo: 
// Tem que resolver as questoes de privilegios.
// IN: bits, port
    if (number == SCI0_PORTSX86_IN)
    {
        return (void *) portsx86_IN ( 
                            (int) (arg2 & 0xFFFFFFFF), 
                            (unsigned short) (arg3 & 0xFFFF) );
    }

// 127 - i/o port out, via ring syscall.
// Permitindo que drivers e servidores em usermode acessem as portas.
// #todo: This operation needs permition?
// #bugbug
// #todo: 
// Tem que resolver as questoes de privilegios.
// IN: bits, port, value
    if (number == SCI0_PORTSX86_OUT)
    {
        portsx86_OUT ( 
            (int) arg2, 
            (unsigned short) (arg3 & 0xFFFF), 
            (unsigned int)   (arg4 & 0xFFFFFFFF) );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 128~129: free


// 130 - Draw text
    if (number == 130)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 131: free

// 132 - Draw a char
// Desenha um caractere e pinta o pano de fundo.
// #todo: We do not have an api routine yet.
// IN: x, y, c, fg color, bg color
    if (number == 132)
    { 
        char_draw(
            (unsigned long)  message_address[0],    // x
            (unsigned long)  message_address[1],    // y 
            (unsigned long)  message_address[2],    // c
            (unsigned long)  message_address[3],    // fg
            (unsigned long)  message_address[4] );  // bg

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 133 - Draw a transparent char.
// Desenha um caractere sem alterar o pano de fundo.
// IN: x, y, color, c
    if (number == 133)
    {
        char_draw_transparent(
            (unsigned long)  message_address[0],   // x
            (unsigned long)  message_address[1],   // y 
            (unsigned long)  message_address[2],   // color
            (unsigned long)  message_address[3] ); // c

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 134~137: free

// 138 - Get key state
// IN: vk.
    if (number == SCI0_GET_KEY_STATE){
        return (void *) keyboardGetKeyState((unsigned char) arg2);
    }

// 139 - Get scancode

// -----------------
// 140~149 (Keyboard stuff?)

// -----------------

// 150 - Create user

// 151 - 151 - Set current user id

// 152 - get uid
    if (number == SCI0_GETCURRENTUSERID){
        return (void *) current_user; 
    }

// 153 - 

// 154 - get gid
    if (number == SCI0_GETCURRENTGROUPID){
        return (void *) current_group; 
    }

// 157~159: Security

// 157 - get user session id
    if (number == SCI0_GETCURRENTUSERSESSION){
        return (void *) current_usersession; 
    }

// 158 - free

// 159 - get current cgroup id (#todo: Change name)
    if (number == SCI0_GETCURRENTDESKTOP){
        return (void *) get_current_cg_id();
    }

// ----------------

// 160 - free

// 161 - get socket IP
// Gramado API socket support. (not libc)
    if (number == 161){
        return (void *) getSocketIPV4((struct socket_d *) arg2);
    }

// 162 - get socket port
// Gramado API socket support. (not libc)
    if (number == 162){
        return (void *) getSocketPort((struct socket_d *) arg2);
    }

// 163 - update socket  
// retorno 0=ok 1=fail
// Gramado API socket support. (not libc)
    if (number == 163){
        return (void *) update_socket ( 
                            (struct socket_d *) arg2, 
                            (unsigned int)     (arg3 & 0xFFFFFFFF), 
                            (unsigned short)   (arg4 & 0xFFFF) );
    }

// 164~169: free
// #todo: Maybe we can reserv them for socket-networking stuff


// 170 - Print Working Directory
// #deprecated: It makes no sense calling the kernel to 
// print the path. The process needs to get this information 
// and print the data using the terminal.
// #bugbug: We need to delete the functions in ring 3 
// that are still calling it.

    if (number == SCI0_PWD)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 171 - Get current volume id
    if (number == SCI0_GETCURRENTVOLUMEID)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) current_volume;
    }

// 172 - Set current volume id
//#bugbug: Estamos modificando, sem aplicar nenhum filtro.
    if (number == SCI0_SETCURRENTVOLUMEID)
    {
        current_volume = (int) arg2;

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 173 - List files
// Lista arquivos de um diretório, dado o número do disco,
// o numero do volume e o número do diretório,
// args in: disk id, volume id, directory id
// See: fs.c
    if (number == SCI0_LISTFILES)
    {
        fsListFiles(arg2, arg3, arg4);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 174 - Search file
// OUT: TRUE or FALSE
    if (number == SCI0_SEARCHFILE){
        debug_print ("sci0: SCI0_SEARCHFILE\n");
        return (void *) search_in_dir ( 
                            (const char *) arg2, 
                            (unsigned long) arg3 );
    }

// 175 - 'cd' command support.
// +Atualiza o pathname na estrutura do processo atual.
// +Atualiza o pathname na string global.
// +Carrega o arquivo referente ao diretório atual.
// See: fs.c
    if (number == 175)
    {
        debug_print("sci0: 175\n");
        sys_cd_command((char *) arg2);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 176 - pathname backup string.
// Remove n nomes de diretório do pathname do processo 
// indicado no argumento.
// Copia o nome para a string global.
    if (number == 176)
    {
        debug_print("sci0: 176\n");
        fs_pathname_backup(CurrentPID, (int) arg3);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 177 -  'dir' command.
// Comando dir no shell.
// Listando arquivos em um diretório dado seu nome.
// #bugbug: Talvez tenhamos que usr a sci2.
// See: fs.c
    if (number == 177)
    {
        debug_print("sci0: [177]\n");
        fsList((const char *) arg2);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 178 - Get file size
// See: sys.c
    if (number == 178){
        return (void *) sys_get_file_size((unsigned char *) arg2);
    }

// 179 - Get file descriptor table size.
    if (number == 179){
        return (void *) sys_getdtablesize();
    }

//----------

// 180~183: Reserved for memory support

// 184 - Getprocess heap pointer
// Pega o endereço do heap do processo dado seu id.
// See: process.c
    if (number == SCI0_GETPROCESSHEAPPOINTER)
    {
        debug_print("sci0: [184]\n");
        return (void *) GetProcessHeapStart((int) arg2);
    }

// 185~189: Reserved for memory support

// ----------
// 190 -  Get cwd string
// IN: ubuf, buffer size.
    if (number == 190)
    {
        return (void *) sys_getcwd(arg2, arg3);
    }

// 191~199: free

//----------
// 200~209: free

//----------
// 210~219: terminal/virtual console support.

// 211
    if (number == SCI0_GETCURRENTTERMINAL)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) current_terminal;
    }

// 212
    if (number == SCI0_SETCURRENTTERMINAL)
    {
        // #todo: Permissions.
        current_terminal = (int) arg2;

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

//----------

// 220
// 221
// 222

// 223 - Get sys time info.
// informaçoes variadas sobre o sys time.
    if (number == 223){
        return (void *) get_systime_info((int) arg2);
    }

// 224 - Get time
    if (number == SCI0_GETTIME){
        return (void *) hal_get_time();
    }

// 225 - Get date
    if (number == SCI0_GETDATE){
        return (void *) hal_get_date();
    }

// 226 - Get kernel semaphore
// Obs: 
// #todo: 
// Poderia ser uma chamada para configurar o posicionamento 
// e outra para configurar as dimensões.
// #todo: Atomic stuff.
    if (number == SCI0_GET_KERNELSEMAPHORE)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) __spinlock_ipc;
    }

// 227 - close gate
// Entering critical section.
// See: te.c
    if (number == SCI0_CLOSE_KERNELSEMAPHORE)
    {
        process_close_gate(CurrentPID);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 228 - open gate
// Exiting critical section.
// #todo: Quando um processo fechar e estiver
// em sua sessão crítica, então devemos liberar
// essa flag. Isso fica mais fácil de lembrar se
// existir uma flag na estrutura de processo.
// See: te.c
    if (number == SCI0_OPEN_KERNELSEMAPHORE)
    {
        process_open_gate(CurrentPID);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 229 - Reserved for semaphore stuff

//---------------------

// 236 - Get tty id
    if (number == 236)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) current_tty;
    }

//---------------------

// 240 - 
    if (number == SCI0_GETCURSORX){
        return (void *) get_cursor_x();
    }

// 241 - 
    if (number == SCI0_GETCURSORY){
        return (void *) get_cursor_y();
    }

    // ...

// 247 - sys_pipe()
    if (number == 247){
        return (void*) sys_pipe((int*) arg2, (int) arg3);
    }

// 248 - sys_execve()
// see: kunistd.c in libk/
    if (number == 248)
    {
        printk("[248]: sys_execve() Not implemented\n");

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) -1;
    }

// =====================================

// 250 - Get system metrics
// IN: index
    if (number == SCI0_SYS_GET_SYSTEM_METRICS){
       return (void *) sys_get_system_metrics((int) arg2);
    }

// ==== 260 mark ===================================================

// 260 - sys_read()
    if (number == 260)
    {
        return (void *) sys_read ( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 );
    }

// 261 - sys_write()
    if (number == 261)
    {
        return (void *) sys_write ( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 );
    }

// 262 - Console read
// range: 0 ~ 3
// chamado por read_VC em ring3.
// IN: fd, buf, count
    if (number == 262){
        return (void *) console_read((int) arg2, 
                            (const void *) arg3, (size_t) arg4 );
    }

// 263 - Console write
// range: 0 ~ 3
// chamado por write_VC em ring3.
// IN: fd, buf, count
    if (number == 263){
        return (void *) console_write ((int) arg2, 
                            (const void *) arg3, (size_t) arg4 );
    }

// 266 - Process get tty
// Pega o número da tty de um processo, dado o pid.
// process.c
// IN: PID.
// OUT: tty id.
    if (number == 266){
        return (void *) process_get_tty((int) arg2);
    }

// Ligar duas tty, dados os pids dos processos que possuem as tty.
// tty/pty.c
// IN: master pid, slave pid.
    //if (number == 267){
    //    return (void *) pty_link_by_pid ( (int) arg2, (int) arg3 );
    //}

// 272 - sys_tty_read
// Channel is a file descriptor in the file list 
// of the current process.
// IN: fd, buf, count.
    if (number == 272)
    {
        return (void *) sys_tty_read ( 
                            (unsigned int) arg2,    // channel 
                            (char *)       arg3,    // buf
                            (int)          arg4 );  // nr
    }

// 273 - sys_tty_write
// Channel is a file descriptor in the file list 
// of the current process.
// IN: fd (channel), buf, count.
    if (number == 273)
    {
        return (void *) sys_tty_write ( 
                            (unsigned int) arg2,    // channel 
                            (char *)       arg3,    // buf
                            (int)          arg4 );  // nr
    }

// 277 - Get current virtual console.
    if (number == 277){
        return (void *) console_get_current_virtual_console();
    }

// 278 - Set current cirtual console.
// #todo: precisa de privilégio. 
    if (number == 278){
        console_set_current_virtual_console((int) arg2);
        return NULL;
    }

// ...

// 288 - Returns the current runlevel
// Permission: Maybe it can be done only by the init process.
    if (number == 288)
    {
        //if (CurrentTID != INIT_TID)
            //return (void*) (-1);
        return (void *) wrappers_get_current_runlevel();
    }

// 289 - Serial debug printk
// See: sys.c
    if (number == 289){
        return (void *) sys_serial_debug_printk((char *) arg2);
    }

    // ...

// 292 - Get memory size in MB
    if (number == 292){
        return (void *) core_get_memory_size_mb();
    }

// 293 - Get boot info
// #bugbug: cuidado.
// get boot info.
// See: info.c
// IN: index to select the info.
    if (number == 293){
        return (void *) info_get_boot_info((int) arg2);
    }

//
/*
 * sys_change_boot_menu_option()
 *
 * System call wrapper to change the boot menu option.
 * Receives one of two values as parameter:
 *   1000 → set boot mode to SHOW MENU ('M')
 *   1001 → set boot mode to SKIP MENU ('S')
 *
 * Internally delegates to ibroker_handle_boot_mode() to update
 * the boot metafile and persist the configuration.
 *
 * Returns 0 on success, -1 on invalid parameter.
 */
    if (number == 294){
        return (void*) sys_change_boot_menu_option(arg2);
    }

// ...

//
// 300 ~ +++  mouse stuff
//

// Get current mouse position.
// When the app wants to know the current mouse position
// ignoring the information provided by the messages.
// The app wants the updated version.


    if (number == 300)
    {
        // #todo: Fill more fields ...
        message_address[0] = 1234;  // sig
        message_address[1] = 4321;  // sig
        message_address[2] = bldisp_get_current_mouse_x();
        message_address[3] = bldisp_get_current_mouse_y();
        // ...

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        // signature
        return (void*) 1234;
        //return NULL;
    }

// 350 - Initialize system component
// Inicializar ou reinicializar componentes do sistema
// depois da inicialização completa do kernel.
// Isso poderá ser chamado pelo init.bin, pelo shell
// ou qualquer outro.
// see: 
    if (number == 350){
        printk("sci0: 350\n"); 
        return (void *) sys_initialize_component((int) arg2);
    }

// ...

// 377 - sys_uname()
// Get info to fill the utsname structure.
// See: sys.c
    if (number == SCI0_SYS_UNAME)
	{
        int_retval = (-EFAULT); //Bad address
        if ((void*) arg2 == NULL)
        {
            // Cleaning the flag
            // t->flags &= ~TF_IN_SYSCALL;

            return (void*) (int_retval & 0xFFFFFFFF);
        }
        int_retval = (int) sys_uname((struct utsname *) arg2);
        if (int_retval < 0)
        {
            // Cleaning the flag
            // t->flags &= ~TF_IN_SYSCALL;

            return (void*) (int_retval & 0xFFFFFFFF);
		}

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

		return NULL;  //ok
    }

// #bugbug
// It crashes the system.
// Clear the screen.
    if (number == 390)
    {
        debug_print("sci0: [390]\n");
        // bg_initialize(,COLOR_BLUE,TRUE);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 391 - Backbuffer draw rectangle
// #bugbug: Is it failing when we try to draw the whole screen?
// debug_print("sci0: [391]\n");
// IN: l,t,w,h,color,rop flags.
    if (number == 391)
    {
        backbuffer_draw_rectangle ( 
            (unsigned long) message_address[0], 
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (unsigned long) message_address[3],
            (unsigned int)  message_address[4],
            (unsigned long) message_address[5] );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// ...

// 512 - Get display server PID for a given cgroup ring0 pointer.
// IN: 
//   arg2 = ring 0 cgroup structure pointer.
// OUT: 
//   pid
    if (number == SCI0_GET_DS_PID)
    {
        debug_print("sci0: SCI0_GET_DS_PID\n");
        cg = (struct cgroup_d *) arg2;
        if ((void *) cg == NULL)
        {
            // Cleaning the flag
            // t->flags &= ~TF_IN_SYSCALL;

            return NULL;
        }
        if ( cg->used == TRUE && cg->magic == 1234 )
        {
            return (void *) cg->service_display_server.pid; 
        }        
        // It means pid=0

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// --------------------------------------------
// 513 - Register the ring3 display server.
// Set display PID for a given cgroup structure.
// Register a display server.
// gramado_server_pids[11] = ws_pid
// Called by the ring 3 display server.
// >> arg2 = ring 0 cgroup structure pointer.
// >> arg3 = The display erver PID.
// IN: 
// cgroup, 
// caller pid.
// see: net.c

    int __ds_ok = FALSE;
    if (number == SCI0_SET_DS_PID)
    {
        debug_print("sci0: SCI0_SET_DS_PID\n");

        __ds_ok = 
            (int) network_register_ring3_display_server(
                (struct cgroup_d *) arg2, (pid_t) arg3 );
        
        if (__ds_ok == TRUE){
            return (void*) TRUE;
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }   

// 514 - free
// 515 - free

// --------------------------------------------
// 518 - Register the ring3 browser.
// Set browser PID for a given cgroup structure.
// Register a display server.
// gramado_server_pids[11] = ws_pid
// Called by the ring 3 display server.
// >> arg2 = cgroup structure pointer.
// >> arg3 = The display erver PID.
// IN: cgroup, caller pid.
// see: network.c

    int browser_server_ok=FALSE;
    if (number == 518)
    {
        debug_print("sci0: 518\n");
        
        browser_server_ok = 
            (int) network_register_ring3_browser(
                (struct cgroup_d *) arg2, (pid_t) arg3 );
        
        if (browser_server_ok == TRUE){
            return (void*) TRUE;
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }   

// --------------------------------------------
// 519 - Get the main cgroup rin 0 pointer.
// This is used to register system components.
// #bugbug
// This is a ring0 pointer.
// A ring3 process can't handle this thing.
// Get current cgroup. (ring0 pointer hahaha)
    if (number == 519)
    {
        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return (void *) system_cg;
    }

// --------------------------------------------------
// 521 - Set ns PID for a given cgroup
// network server
// Register a network server.
    if (number == 521)
    {
        cg = (struct cgroup_d *) arg2;
        if ((void *) cg != NULL)
        {
            if (cg->used == TRUE && cg->magic == 1234)
            {
                cg->service_network_server.pid = (pid_t) arg3;
                socket_set_gramado_server_pid (
                    GRAMADO_PORT_NS,
                    (pid_t) CurrentPID 
                );

                return (void *) TRUE;  //ok 
            }
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL; //fail
    }    

    //...

// 600 - dup
    if (number == 600){
        return (void *) sys_dup( (int) arg2 );  
    }
// 601 - dup2
    if (number == 601){
        return (void *) sys_dup2( (int) arg2, (int) arg3 );
    }
// 602 - dup3
    if (number == 602){
        return (void *) sys_dup3( (int) arg2, (int) arg3, (int) arg4 );
    }

// 603 - sys_lseek()
// See: kunistd.c
// IN: fd, offset, whence.
    if (number == SCI0_SYS_LSEEK)
    {
        return (void *) sys_lseek ( 
                            (int)   arg2, 
                            (off_t) arg3, 
                            (int)   arg4 );
    }

// #test: fstat() support
    if (number == 610)
        return NULL;

// ...

// 640 - Lock the taskswtiching.
// Only the init thread can call this service.
    if (number == 640)
    {
        if (CurrentTID == INIT_TID){
            taskswitch_lock();
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 641 - Unlock taskswitching
// Only the init thread can call this service.
    if (number == 641)
    {
        if (CurrentTID == INIT_TID){
            taskswitch_unlock();
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 642 Lock the scheduler
// Only the init thread can call this service.
    if (number == 642)
    {
        if (CurrentTID == INIT_TID){
            scheduler_lock();
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 643 - Unlock scheduler
// Only the init thread can call this service.
    if (number == 643)
    {
        if (CurrentTID == INIT_TID){
            scheduler_unlock();
        }

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// ...

// 770 - Show device list.
    if (number == 770)
    {
        // #bugbug
        // Showing only one type of object,
        devmgr_show_device_list(ObjectTypeTTY);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// ...

// 777 - cpu usage for idle thread.
    if (number == 777){
        return (void *) profiler_percentage_idle_thread;
    }

// ...

// 801 - get host name
// see: kunistd.c
    if (number == 801){
        return (void *) sys_gethostname((char *) arg2);
    }
// 802 - set host name
// see: kunistd.c
    if (number == 802)
    {
        // #todo: Lenght
        // IN: name, lenght
        return (void *) sys_sethostname((const char *) arg2,0); 
    }

// 803 - Get user name
    if (number == 803){
        return (void *) sys_getusername((char *) arg2);
    }
// 804 - Set user name
    if (number == 804){
        return (void *) sys_setusername((const char *) arg2); 
    }

// ...

// 808 - pts name
// #todo
// supporting ptsname libc function
// get_ptsname
// #todo: Change the name to sys_ptsname()
// IN: fd do master, buffer em ring3 para o nome, buflen.
    if (number == 808){
        return (void *) __ptsname( (int) arg2, 
                            (char *) arg3, (size_t) arg4 ); 
    }

// 809 - pts name
// (#bugbug: The same as above?)
//#todo
//supporting ptsname_r libc function
// #todo: Change the name to sys_ptsname()
//IN: fd do master, buffer e buflen.
    if ( number == 809 ){
        return (void *) __ptsname ( (int) arg2, 
                            (char *) arg3, (size_t) arg4 ); 
    } 

// ...

// 880 - Get process stats given pid
// IN: pid, index
    if (number == 880){
       return (void *) get_process_stats( (pid_t) arg2, (int) arg3 );
    }

// 881 - Get thread stats given tid
// IN: tid, number
    if (number == 881){
        return (void *) GetThreadStats( (int) arg2, (int) arg3 );
    }

// 882 - Get process name
// IN: PID, ubuffer.
    if (number == 882){
        return (void *) get_process_name((pid_t) arg2, (char *) arg3);
    }

// 883 - Get thread name
    if (number == 883){
        return (void *) get_thread_name((tid_t) arg2, (char *) arg3);
    }

// 884 - sys_alarm()
// See: sys.c
    if (number == SCI_SYS_ALARM){
        return (void *) sys_alarm((unsigned long) arg2);
    }

// ...

// 891 - Allocate shared ring3 pages.
    if (number == 891){
        debug_print("sci0: 891, Allocate shared ring3 pages\n");
        return (void *) core_alloc_shared_ring3_pages( 
            (pid_t) CurrentPID, (int) arg2 );
    }

// 892 - Setup the thread's surface rectangle.
// l,t,w,h
    if (number == 892)
    {
        __setup_surface_rectangle( 
            (unsigned long) message_address[0], 
            (unsigned long) message_address[1],
            (unsigned long) message_address[2],
            (unsigned long) message_address[3] );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 893 - Invalidate the thread's surface rectangle
    if (number == 893)
    {
        __invalidate_surface_rectangle();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

    //...

// 896 - Invalidate the whole screen
    if (number == 896)
    {
        invalidate_screen();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 897 - ?? (create rectangle?)
// Set up and draw the main surface for a thread.
    if (number == 897)
    {
        __service897();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 898 - Enter the kernel console. (enable prompt)
    if (number == 898){
        input_enter_kernel_console();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }
// 899 - Exit the kernel console. (disable prompt)
    if (number == 899){
        input_exit_kernel_console();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// ...

// A thread wants to configure if it will block on
// empty message queue or not.
// See: thread.c
// IN:
// + caller tid
// + target tid
// + event number.
    if (number == 911)
    {
        return (void*) sys_notify_event( 
            (tid_t) CurrentTID,
            (tid_t) (arg2 & 0xFFFFFFFF), 
            (int)   (arg3 & 0xFFFFFFFF) );
    }

// A thread wants to configure if it will block on
// empty message queue or not.
// See: thread.c
// IN:
// + caller tid
// + option number
// + extra value number
    if (number == 912)
    {
        return (void*) sys_msgctl( 
            (tid_t) CurrentTID, 
            (int) (arg2 & 0xFFFFFFFF),
            (int) (arg3 & 0xFFFFFFFF) );
    }

// 913 - Sleep if socket is empty
// is the socket full?
// IN: fd
// OUT: -1= error; FALSE= nao pode ler; TRUE= pode ler.
// See: sys.c
    if (number == 913){
        return (void *) sys_sleep_if_socket_is_empty(arg2);
    }

// ...

// 940 - Use wink windowing system
// See: wink.c
    if (number == 940)
    {
        wink_use_windowing_system();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }
    // ...

// get screen window.
// #todo. checar validade
    //if ( number == 955 ){  return (void *) gui->screen;  } 
    
    //if ( number == 956 ){  return (void *) gui->background; } 

// get main window.
// #todo. checar validade
    //if ( number == 957 ){ return (void *) gui->main; }  

// 970 - Create request.
// ?? #bugbug
// A interrupção não conseguirá retornar para a mesma thread.
// Chamará o scheduler por conta própria.
// IN: reason, reason
    if (number == 970)
    {
        // #suspended
        /*
        create_request ( 
            (unsigned long) 15,      // number 
            (int) 1,                 // status 
            (int) 0,                 // timeout. 0=imediatamente.
            (pid_t) CurrentPID,      // target_pid
            (tid_t) CurrentTID,      // target_tid
            (int) 0,                 // msg  
            (unsigned long) arg2,    // long1  
            (unsigned long) arg3 );  // long2
        */

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 999 - Show root files system info.
// Print into the raw kernel console.
    if (number == 999)
    {
        fs_show_root_fs_info();

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 1000 - sys_socket() 
// See: socket.c
// family, type, protocol
    if (number == __SCI0_SYS_SOCKET)
    {
        return (void *) sys_socket( (int) arg2, (int) arg3, (int) arg4 );
    }

// 1001 - sys_connect()
// fd, sockaddr struct pointer, addr len.
    if (number == __SCI0_SYS_CONNECT)
    {
        return (void *) sys_connect ( 
                            (int) arg2, 
                            (const struct sockaddr *) arg3,
                            (socklen_t) arg4 );
    }

// 1002 - sys_accept()
// This is the unix standard method.
// Our major goal is to return the fd for the client socket file.
// #bugbug: Work in progress.
// fd, sockaddr struct pointer, addr len pointer.
    if (number == __SCI0_SYS_ACCEPT)
    {
        return (void *) sys_accept ( 
                            (int) arg2, 
                            (struct sockaddr *) arg3, 
                            (socklen_t *) arg4 ); 
    }

// 1003 - sys_bind()
// fd, sockaddr struct pointer, addr len.
    if (number == __SCI0_SYS_BIND)
    {
        return (void *) sys_bind ( 
                            (int) arg2, 
                            (const struct sockaddr *) arg3,
                            (socklen_t) arg4 );
    }

// 1004 - sys_listen()
// IN: fd, backlog
// see: 
    if (number == __SCI0_SYS_LISTEN)
    {
        return (void *) sys_listen((int) arg2, (int) arg3);  
    }

// 1005 - Nothing
// Reserved for socket related thing?

// 1006 - Set socket gramado port
// Salvar um pid em uma das portas.
// IN: gramado port, PID

    if (number == 1006)
    {
        return (void *) socket_set_gramado_server_pid ( 
            (int) arg2, 
            (int) arg3 
        );
    }

// 1007 - sys_getsockname()
// fd, sockaddr struct pointer, addr len.

    if (number == 1007)
    {
        return (void *) sys_getsockname ( 
                            (int) arg2, 
                            (struct sockaddr *) arg3,
                            (socklen_t *) arg4 );
     }

// 1008 - Show socket info for a process
// IN: pid
    if (number == 1008)
    {
        show_socket_for_a_process((int) arg2);

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 1009 - socket shutdown
// libc: shutdown() IN: fd, how
    if (number == 1009)
    {
        sys_socket_shutdown( (int) arg2, (int) arg3 );

        // Cleaning the flag
        // t->flags &= ~TF_IN_SYSCALL;

        return NULL;
    }

// 1010 - sys_ioctl()
// IN: fd, request, arg
// See: fs.c
    if (number == __SCI0_SYS_IOCTL)
    {
        return (void *) sys_ioctl ( 
                            (int) arg2, 
                            (unsigned long) arg3, 
                            (unsigned long) arg4 );
    }

// 1011 - sys_fcntl()
// See: sys.c    
    if (number == __SCI0_SYS_FCNTL)
    {
        return (void *) sys_fcntl ( 
                            (int) arg2, 
                            (int) arg3, 
                            (unsigned long) arg4 );
    }

// 1012 - Setup stdin pointer
// ?? #bugbug
// See: kstdio
// IN: fd

    if (number == 1012)
    {
        return (void *) sys_setup_stdin((int) arg2);
    }

// ...

    // __default_syscall_counter++;

// Cleaning the flag
    // t->flags &= ~TF_IN_SYSCALL;

    return NULL;
}

//
// End
//

