// sci2.c - Interrupt 0x82
// (System Call Interface).
// System Service Dispatcher.
// Handlers for the system interrupts.
// Created by Fred Nora


#include <kernel.h>

// This routine was called by the interrupt handler in x64sc.c.
// Getting requests from ring3 applications via systemcalls.
// :: Services in kernel.

// Level 2 interface

void *sci2 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 )
{
// #ps: It uses the prefix go_xxxx()

// Thread
    struct te_d *p;      // thread environment
    tid_t CurrentTID = -1;

    struct thread_d *t;  // thread
    pid_t CurrentPID = -1;

    // #todo: Get the current value
    int lapic_info_id = 0; // BSP
    CurrentTID = (tid_t) lapic_info[lapic_info_id].current_tid;

    // Get PID for the current process for a given core.
    // IN: core id

    CurrentPID = (pid_t) get_current_process(0);

    // Global counter for syscalls.
    g_profiler_ints_syscall_counter++;

// #test
// ---------------------------------
    if ( CurrentTID<0 || CurrentTID >= THREAD_COUNT_MAX )
    { 
        return NULL;
    }
    t = (struct thread_d *) threadList[CurrentTID];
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


    // debug_print("sci2: [TODO]\n");

// Profiling in the process structure.

// Permission

    if (CurrentPID < 0 || CurrentPID >= PROCESS_COUNT_MAX)
    {
        panic("sci2: CurrentPID\n");
    }

    p = (struct te_d *) teList[CurrentPID];
    if ((void*) p == NULL){
        debug_print("sci2: p\n");
        panic("sci2: p\n");
    }
    if ( p->used != TRUE || p->magic != 1234 ){
        debug_print("sci2: p validation\n");
        panic("sci2: p validation\n");
    }

// Environment subsystem
    if ( p->personality != PERSONALITY_POSIX &&
         p->personality != PERSONALITY_GRAMADO )
    {
        panic("sci2: Personality\n");
    }

// Counting syscalls ...
    p->syscalls_counter++;

//
// Switch
//

    //if (number == 0)
        //return NULL;

// 1 - Set magic (in kernel console)
// #todo: This operation needs permition?
    if (number == 1){
        //CONSOLE_TTYS[fg_console].magic = arg2;
        return NULL;
    }

// 2 - Get magic (in kernel console)
    if (number == 2){
        return (void*) CONSOLE_TTYS[fg_console].magic;
    }

// 3 - Get system metrics
    if (number == 3)
    {
        //return (void*) sys_get_system_metrics(arg2);
        return (void*) go_get_system_metrics(arg2);
    }

// 4 - ioctl() handler.
// See: fs.c
// IN: fd, request, arg
    if (number == 4){
        debug_print("sci2: [4] ioctl\n");
        // #todo
        //return (void*) sys_ioctl ( (int) arg2, (unsigned long) arg3, (unsigned long) arg4 );
        return NULL;
    }

// 5 - fcntl() implementation.
// See: ?
    if (number == 5)
    {
        debug_print("sci2: [5] fcntl\n");
        //return (void*) sys_fcntl( (int) arg2, (int) arg3, (unsigned long) arg4 );
        return (void*) go_fcntl( (int) arg2, (int) arg3, (unsigned long) arg4 );
    }

// 18 - read() implementation.
// See: fs.c
    if (number == SCI2_SYS_READ)
    {
        //return (void *) sys_read( 
        //                    (unsigned int) arg2, 
        //                    (char *)       arg3, 
        //                    (int)          arg4 );

        return (void *) go_read( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 );
    }

// 19 - write() implementation.
// See: fs.c
    if (number == SCI2_SYS_WRITE)
    {
        //return (void *) sys_write ( 
        //                    (unsigned int) arg2, 
        //                    (char *)       arg3, 
        //                    (int)          arg4 );

        return (void *) go_write ( 
                            (unsigned int) arg2, 
                            (char *)       arg3, 
                            (int)          arg4 );

    }

    // ...

// 265 - yield
//  + Set a flag that this thread will be preempted.
// See: sched.c
    if (number == 265)
    {
        go_yield(CurrentTID);
        return NULL; 
    }

// 266 - sleep
// Sleep until.
// #todo: Explaint it better here.
// #bugbug
// We cant drastically change the state of a thread,
// we need to schedule that operation.
// given to the ts the opportunity to do that 
// in the right moment. As well as we do for the yield operation.
// Agendando a operação de sleep.
// O ts vai fazer isso quando for seguro.
// IN: tid, ms
// see: sched.c

    if (number == 266)
    {
        go_sleep( (tid_t) CurrentTID, (unsigned long) arg2 );
        return NULL;
    }


//
// ======== Cut off ======================
//


// #test
// Our goal here is ncluding a second number for the syscalls above 1023.
// These numbers will be lower than 1024.
// #todo: For the future we can delete the number above 1023.
// This we we can build a table with 1024 entries for the syscalls.
// Lets use these:
//
// 300 <<<<< 
// 400 <<<<< 
// 500 <<<<< 
// 600 <<<<< 

// #todo: 
// Our goal here is removing the bigger number when it has two of them.

// 300 - sys_ioctl()
// See: fs.c
// IN: fd, request, arg

    if (number == 300)
    {
        debug_print("sci2: [SCI2_SYS_IOCTL] ioctl\n");

        return (void *) go_ioctl ( 
                            (int) arg2, 
                            (unsigned long) arg3, 
                            (unsigned long) arg4 );
    }

// 301 - sys_fcntl()
// (second time) see: number 5.
// See: sys.c

    if (number == 301)
    {
        debug_print("sci2: [SCI2_SYS_FCNTL] fcntl\n");

        return (void *) go_fcntl (
                            (int) arg2, 
                            (int) arg3, 
                            (unsigned long) arg4 );
    }

// 302 - Nothing

// 303
// Clear the fg console background with a given color.
// Do not change the colors.

    unsigned int bg_color = COLOR_BLACK;
    unsigned int fg_color = COLOR_WHITE;

    if (number == 303)
    {
        if (fg_console < 0)
            return NULL;
        if (fg_console >= CONSOLETTYS_COUNT_MAX){
            return NULL;
        }
        bg_color = (unsigned int) CONSOLE_TTYS[fg_console].bg_color;
        fg_color = (unsigned int) CONSOLE_TTYS[fg_console].fg_color;
        // IN: bg color, fg color, console number.
        // OUT: Number of bytes written.
        console_clear_imp( bg_color, fg_color, fg_console );
        return NULL;
    }

// 304
// Change the foreground color of the current console.
    if (number == 304)
    {
        if (fg_console<0 || fg_console > 3){
            return NULL;
        }

        // #bugbug
        // #deprecated
        // Cant change the kernel consoles.
        // Only the other ttys.
        // CONSOLE_TTYS[fg_console].fg_color = (unsigned int) arg2;

        return NULL;
    }

//
// ====================================================================
//

// #todo: 
// Our goal here is removing the bigger number when it has two of them.

// ----------------------------------
// 400 - sys_set_file_sync
// Configurando sincronização de leitura e escrita em arquivo.
// principalmente socket.
// A estrutura de arquivo contém uma estrutura de sincronização de leitura e escrita.
// #ok: podemos usar ioctl
// See: fs.c

    if (number == 400)
    {
        // IN: fd, request, data
        go_set_file_sync((int) arg2, (int) arg3, (int) arg4);
        return NULL;
    }

// ----------------------------------
// 401 - sys_get_file_sync
// Pegando informação sobre sincronização de leitura e escrita de arquivos.
// principalmente para socket.
// A estrutura de arquivo contém uma estrutura de sincronização de leitura e escrita.
// #ok: podemos usar ioctl
// See: fs.c
// IN: fd, request
    if (number == 401)
    {
        return (void*) go_get_file_sync((int) arg2, (int) arg3);
    }

//
// Global sync
//

// Global sync - Not used anymore.

// ============
// See: sys.c
// Set action.
// 402
    if (number == 402)
    {
        go_set_global_sync( (int) arg2, (int) arg3, (int) arg4 );
        return NULL;
    }
// Get action.
// 403
    if (number == 403)
    {
        return (void*) go_get_global_sync( (int) arg2, (int) arg3 );
    }
// Create sync.
// OUT: sync id.
// 404
    if (number == 404)
    {
        return (void*) go_create_new_sync();
    }
// Get sync id.
// Provisorio para teste
// 405
    if(number == 405)
    {
        return (void*) go_get_saved_sync();
    }
//=====

//
// Sync in file
//

// ===============
// Set file sync action
// IN: fd, request, data
// see: fs.c
// 406
    if (number == 406)
    {
        go_set_file_sync( (int) arg2, (int) arg3, (int) arg4 );
        return NULL;
    }
// Get file sync action
// IN: fd, request
// see: fs.c
// 407
    if (number == 407)
    {
        return (void*) go_get_file_sync( (int) arg2, (int) arg3 );
    }
// ===============

// 408
// Save FAT cache into the disk.
// FAT cache.
// This is the FAT cache for the system disk.
// The boot partition.

    int savefat_Status = -1;

    if (number == 408)
    {
        savefat_Status = (int) fs_save_fat16_cache();
        if ( savefat_Status < 0 || 
             g_fat_cache_saved != FAT_CACHE_SAVED )
        {
            panic("sci2: [408] Couldn't save FAT\n");
        }
        return NULL;
    }

// 409 - nothing

// 410 - Get the tid of the current thread of a given core

    if (number == 410)
    {
        // #bugbug: Using BSP
        return (void*) GetCurrentTID( lapic_info_id );
    }

// -----------------------------
// 411
// Set the foreground thread given it's tid
// #todo: We need a method for that.
// IN: arg2 = tid
// #test
// The permission to change the foreground thread 
// depends on the input authority.

    if (number == 411)
    {
        //printk("411: BEGIN — CurrentTID=%d arg2=%d\n",
           //CurrentTID, arg2);

        //debug_print("sci2: [411] set foreground thread tid\n");

        // The permission is ok if the current thread (caller) 
        // is the display server and the input authority is AUTH_DISPLAY_SERVER. 
        // See: DisplayServerInfo.tid
        // The permission is also ok is the current thread (caller)  
        // is not the display server and the input authority is AUTH_NO_GUI.

        // We can create a worker:
        // bool has_input_authority(int caller_tid) ??

        // The display server is trying to change the foreground thread.
        // The display server is the input authority.
        if ( CurrentTID == DisplayServerInfo.tid && 
             InputAuthority.current_authority == AUTH_DISPLAY_SERVER )
        {
            // #debug
            // ok. This is the best case.
            printk("411: tid=ds | auth=ds\n");
        }

        // Some process that is not the display server 
        // is trying to change the foreground thread.
        // The display server is the input authority.
        if ( CurrentTID != DisplayServerInfo.tid && 
             InputAuthority.current_authority == AUTH_DISPLAY_SERVER )
        {
            // #debug
            // #bugbug: Only the display server can chage the 
            // forground thread when the authority is ds.
            // We can use the activation or focus to set up the foreground thread.
            printk("411: tid!=ds | auth=ds\n");
        }

        //Change the priority of the old foreground thread?
        //set_thread_priority( threadList[foreground_thread], PRIORITY_NORMAL);
        if (arg2<0 || arg2>=THREAD_COUNT_MAX)
        {
            return NULL;
        }
        t = (struct thread_d *) threadList[arg2];
        if ((void*) t == NULL){
            return NULL;
        }
        //printk("411: thread[%d]: used=%d magic=%d tid=%d state=%d\n",
           //arg2, t->used, t->magic, t->tid, t->state);

        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }
        // Redundant (Something is very wrong here)
        if (arg2 != t->tid)
        {
            //printk("411: arg2 != t->tid\n");
            return NULL;
        }
        // Invalid state,
        // We can't give input focus to a thread in zombie state.
        //printk("411: thread state validation 1\n");
        if (t->state == RUNNING || t->state == READY || t->state == STANDBY)
        {
            //printk("411: thread state validation 2\n");

            //Giving more credits. But the scheduler will balance
            //it at the and of the round.
            //t->quantum = QUANTUM_FIRST_PLANE;
            t->quantum = (QUANTUM_MAX + 88);
            t->priority = PRIORITY_MAX;
        
            //#test
            //t->signal |= 1<<(SIGALRM-1);
            //t->signal |= 1<<(SIGKILL-1);

            foreground_thread = (int) arg2;
            printk("411: New foreground thread %d\n", foreground_thread);

            // #deprecated
            // it will select the next input reponder.
            // set_input_responder_tid(foreground_thread);

            do_credits(foreground_thread);
            do_credits(foreground_thread);

            // #test: Selecting the timeout thread, that will have priority in the round.
            // Cutting the round and selecting it as next.
            //ev_responder_thread = (struct thread_d *) t;
            //ev_responder_thread->has_pending_event = TRUE;
        }

        return NULL;
    }

// Lose the input focus.
// We don't wanna be the foreground thread anymore.
// #test
// The permission to change the foreground thread 
// depends on the input authority.
// 412 

    if (number == 412)
    {
        debug_print("sci2: [412] lose input focus\n");

        // The permission is ok if the current thread (caller) 
        // is the display server and the input authority is AUTH_DISPLAY_SERVER. 
        // See: DisplayServerInfo.tid
        // The permission is also ok is the current thread (caller)  
        // is not the display server and the input authority is AUTH_NO_GUI.

        /*
        // The display server is trying to change the foreground thread.
        // The display server is the input authority.
        if ( CurrentTID == DisplayServerInfo.tid && 
             InputAuthority.current_authority == AUTH_DISPLAY_SERVER )
        {
            // #debug
            printk("412: tid=ds | auth=ds\n");
        }
        */

        /*
        // Some process that is not the display server 
        // is trying to change the foreground thread.
        // The display server is the input authority.
        if ( CurrentTID != DisplayServerInfo.tid && 
             InputAuthority.current_authority == AUTH_DISPLAY_SERVER )
        {
            // #debug
            printk("412: tid!=ds | auth=ds\n");
        }
        */

        //Change the priority of the old foreground thread?
        //set_thread_priority( threadList[foreground_thread], PRIORITY_NORMAL);
        if (arg2<0 || arg2>=THREAD_COUNT_MAX)
        {
            return NULL;
        }
        t = (struct thread_d *) threadList[arg2];
        if ((void*) t == NULL){
            return NULL;
        }
        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }
        // Redundant (Something is very wrong here)
        if (arg2 != t->tid){
            return NULL;
        }
        // Invalid state
        if (t->state == DEAD){
            return NULL;
        }
        // Invalid state
        if (t->state == ZOMBIE){
            return NULL;
        }
        if (t->state == RUNNING || t->state == READY)
        {
            if (arg2 == foreground_thread){
                foreground_thread = -1;
            }
        }

        return NULL;
    }

// Delegate a second stdin reader for the foreground thread.
// Only the foreground thread can change this.
// Kernel service
// Delegate foreground to the child.
// 413

    if (number == 413)
    {
        // The authority is the fg thread
        if (CurrentTID != foreground_thread)
            return NULL;
        if (foreground_thread < 0 || foreground_thread >= THREAD_COUNT_MAX)
            return NULL;
        struct thread_d *fg0000 = 
            (struct thread_d *) threadList[foreground_thread];
        if ((void*) fg0000 == NULL)
            return NULL;
        if (fg0000->magic != 1234)
            return NULL;
        // Allow a second reader
        fg0000->stdin_second_reader_tid = (tid_t) (arg2 & 0xFFFFFFFF);
        // What is this?
        special_reader = (tid_t) (arg2 & 0xFFFFFFFF);
        return NULL;
    }

// 414 ??
// #test
// We are saying that this thread will not receive any input at all.
// This way the terminal keeps receiving input.
// #todo
// This flag where the terminal selects the input mode of the child is working. ... 
// but for now im doing it after the launch. 
// We need to incorporate it to the launch syscall.
// The launch syscall needs more parameters.
// This thread will not be setted as foreground thread.
// The terminal wants that the shell do not receive input,
// because the input needs to stay with the terminal.

    if (number == 414)
    {
        tid_t __thistid = (tid_t) (arg2 & 0xFFFFFFFF);
        struct thread_d *this_thread = 
            (struct thread_d *) threadList[__thistid];
        if ((void*) this_thread == NULL)
            return NULL;
        if (this_thread->magic != 1234)
            return NULL;
        // This thread do not want input
        this_thread->input_mode = IM_NO_INPUT;
        return NULL;
    }

// ...

// Get Init PID
// 420

    if (number == 420)
    { 
        return (void*) GRAMADO_PID_INIT;
    }

// Get Init TID
// 421

    if (number == 421)
    {
        return (void*) INIT_TID;
    }

// =====================================================

//
// Network
//

// 500 - Nothing

// #todo:
// We can put all the network services in a single dialog function.
// Just like a procedure. networkProcesure(....);

// 501 - Lock or unlock the network

    if (number == 501)
    {
        if (arg2 == TRUE)
            networkUnlock();
        if (arg2 == FALSE)
            networkLock();

        return NULL;
    }

// 502 - Get network status

    if (number == 502)
    {
        return (void*) networkGetStatus();
    }


// 503 - Test some net components

    if (number == 503)
    {
        switch (arg2){
        case 1:  network_send_arp_request();  break;
        case 2:  network_test_udp();          break;
        case 3:  network_initialize_dhcp();   break;
        // case 4: break;
        // case 5: break;
        // case 6: break;
        // ...
        // default: break;
        };
        return NULL;
    }

// =================================

// #test
// 504 - Send ARP

    /*
    //#todo
    if (number == 504)
    {
        network_send_arp(...); //see arp.c
        return NULL;
    }
    */

// #test
// 505 - Send ETHERNET

    /*
    //#todo
    if (number == 505)
    {
        ethernet_send(...); //see ethernet.c
        return NULL;
    }
    */

// #test
// 506 - Send IP

// #test
// 507 - Send UDP

    /*
    // #todo
    // arg2 needs to have a pointer to a table
    // full of parameters.
    if (number == 507)
    {
        network_send_udp( 
            dhcp_info.your_ipv4,   // scr ip
            &message_buffer[0],    // dst ip  (4bytes + 4bytes pad)
            &message_buffer[1],    // dst mac  (6bytes + 2bytes pad)
            &message_buffer[2],    // source port  (2bytes + 6pads)
            &message_buffer[3],    // dst port     (2bytes + 6pads)
            &message_buffer[4],    // frame address
            &message_buffer[5] );  // frame lenght
        return NULL;
    }
    */

// #test
// 508 - Send TCP

// #test
// 509 - network_send_raw_packet

    if (number == 509)
    {
        //if ((void*)currentNIC == NULL)
            //return NULL;
        network_send_raw_packet (
            (size_t) arg3,          // Frame lenght
            (const char *) arg2 );  // Frame address

        return NULL;
    }

//--------------
// #test
// 510 - Nothing

//--------------
// 511 - PS2 full initialization
// Depending on the current virtualization.
// see: hv.c

    if (number == 511)
    {
        // Checking the virtualization
        // hv_ps2_full_initialization();

        // Without checking the virtualization.
        DDINIT_ps2();
        return NULL;
    }

//
// ===========================================================
//

// 600
// #important: We're avoiding the callback support.
// Callback support.
// see: ts.c
// see: pit.c
// arg2 = address
// arg3 = pid
// arg4 = signature
// We built good routines for callback support.
// But we're not gonna use them now ...
// Remember the restorer interrupt.
// Installing a ring 3 callback handler for the current thread.

    if (number == 600)
    {
        tid_t cb_target_tid = CurrentTID;
        if (cb_target_tid < 0 || cb_target_tid >= THREAD_COUNT_MAX)
            return NULL;
        t = (struct thread_d *) threadList[cb_target_tid];
        if ((void*) t == NULL){
            return NULL;
        }
        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }
        // Install the r3 procedure
        t->cb_r3_address = (unsigned long) arg2;
        printk("600: Callback handler installed\n");

        return NULL;
    }

// 601
// Put the thread into the alertable state
// This is necessary for callback to happen

    if (number == 601)
    {
       tid_t alertable_target_tid = CurrentTID;
        if (alertable_target_tid < 0 || alertable_target_tid >= THREAD_COUNT_MAX)
            return NULL;
        t = (struct thread_d *) threadList[alertable_target_tid];
        if ((void*) t == NULL){
            return NULL;
        }
        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }
        // There is no ring 3 handlers installed yet.
        // We can't accept the alertable state if there is no
        // ring 3 callback trampoline registeres.
        if (t->cb_r3_address == 0)
            return NULL;
        // #todo
        // Validate inflight state: 
        // Reject alertable when a callback delivery is already in progress.
        // Update this flag after the callback restorer.
        //if (t->callback_in_progress == TRUE)
            //return NULL;
        // Install the r3 procedure
        t->is_alertable = TRUE;
        printk("601: Enter in alertable state\n");
        return NULL;
    }


// ...

// 610
// Inject a cmdline into the thread structure 
// for sharing it with the child.

    if (number == 610)
    {
        if (CurrentTID < 0 || CurrentTID >= THREAD_COUNT_MAX)
            return NULL;
        t = (struct thread_d *) threadList[CurrentTID];
        if ((void*) t == NULL){
            return NULL;
        }
        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }

        // Copy from userbuffer
        memset(t->cmdline, 0, 512-1);
        if (arg2 != 0){
            strncpy(t->cmdline, arg2, 512-1);
            t->cmdline[511] = '\0'; // ensure null termination
        }
        t->has_cmdline = TRUE;  // set flag

        return NULL;
    }

// 611
// Read a cmdline from the thread structure.
// Probably shared by the father

    if (number == 611)
    {
        if (CurrentTID < 0 || CurrentTID >= THREAD_COUNT_MAX)
            return NULL;
        t = (struct thread_d *) threadList[CurrentTID];
        if ((void*) t == NULL){
            return NULL;
        }
        if (t->used != TRUE){
            return NULL;
        }
        if (t->magic != 1234){
            return NULL;
        }

        if (t->has_cmdline != TRUE)
            return NULL;

        // Copy to userbuffer 
        char *p_ubuf = (char *) arg2;       
        if (p_ubuf != 0){
            strncpy(p_ubuf, t->cmdline, 512-1);
            p_ubuf[511] = 0;
        }
        return NULL;
    }


//
// ==================================
//

// #test
// 777 - Implementation of rtl_nice() from ring 3 library. 
// The real nice() posix sends an increment value.
// But our sys_nice receives a decrement value.
// IN: decrement.

    if (number == 777)
    {
        // IN: decrement, current core
        go_nice(1, 0);
        return NULL;   
    }

/*
// #todo
// The implementation of nice() receiving a value as decrement.
    if (number == 778)
    {
        // IN: decrement, current core
        sys_nice(arg2);
        return NULL;   
    }
*/

//
// =============================
//

// Get process info given an index.
// Just some few elements.
    if (number == 800)
    {
        switch (arg2) {
        // PID
        case 100:
            return (void*) p->pid;
            break;
        // PPID
        case 101:
            return (void*) p->ppid;
            break;
        // Instance ID. The physiscal address.
        case 102:
            return (void*) p->ImagePA;
            break;
        // ...
        default:
            return NULL;
            break;
        };
    }

// Get thread info given an index.
// Just some few elements.
    if (number == 801)
    {
        switch (arg2) {
        // TID
        case 100:
            return (void*) t->tid;
            break;
        // The thread group id,
        // also known as 'thread environment id'
        // (fka PID) 
        case 101:
            return (void*) t->tgid;
            break;
        // ...
        default:
            // #todo return -1;
            return NULL;  //#bugbug
            break;
        };
    }

// #test
// Draw the mouse cursor reusing the old position.
    if (number == 820)
    {
        bldisp_display_mouse_cursor();
        return NULL; 
    }

// #test
// 850 - Create a window object
// #ps: This is a work in progress.

    if (number == 850)
    {
        struct WND_d *tmp_wproxy;
        tmp_wproxy = (struct WND_d *) windowCreateObject();
        if ((void*) tmp_wproxy == NULL) {
            return NULL;
        }
        tmp_wproxy->used = TRUE;
        tmp_wproxy->magic = 1234;

        // Invalid index.
        if (arg2 < 0)
            return NULL;
    
        // Save the index for the window object.
        // tmp_wproxy->wid = (int) arg2;
        tmp_wproxy->wid = (int) -1;  // Invalid index

        // #todo
        // Maybe we can save the pointer into a list.
        // Create wproxyList[]?

        // Return the ring 0 pointer for the wproxy object.
        // return (void *) tmp_wproxy;

        // or Return the index for the wproxy object
        // inside the wproxyList[] list.
        return (void *) tmp_wproxy->wid;
    }


// ---------------------------
// 900 - copy process 
// For rtl_clone_and_execute().
// Clona e executa o filho dado o nome do filho.
// O filho inicia sua execução do início da imagem.
// #bugbug: Isso às vezes falha na máquina real.
// #todo: Use more arguments.
// See: clone.c

    // number = syscall number (900)
    // arg2   = file name (string in userland)
    // arg3   = clone_flags
    // arg4   = Nothing?

// IN: 
//   + file name, 
//   + parent pid, 
//   + clone flags.
// OUT: Child's PID.

    char *c__name = (char *) arg2;
    pid_t c__parent_pid = (pid_t) CurrentPID;
    unsigned long c__flags = (unsigned long) arg3;
    unsigned long c__extra = (unsigned long) arg4;

    if (number == SCI2_COPY_PROCESS)
    {
        //printk("sci2: copy_process called by pid{%d}\n", CurrentPID);

        /*
        return (void *) copy_process( 
                            (const char *)  c__name, 
                            (pid_t)         c__parent_pid, 
                            (unsigned long) c__flags );
        */

        // #test
        //return (void *) copy_process00( 
        //                    (const char *)  c__name, 
        //                    (pid_t)         c__parent_pid, 
        //                    (unsigned long) c__flags,
        //                    (unsigned long) c__extra );

        // #test
        return (void *) sys_copy_process( 
                            (const char *)  c__name, 
                            (pid_t)         c__parent_pid, 
                            (unsigned long) c__flags,
                            (unsigned long) c__extra );
    }

// ----------------------------------
// 901 - ??
// This process is telling us that he wants
// to be treated as a terminal,
// giving him the permission to create Connectors[i].

    if (number == 901)
    {
        // Already done.
        if (p->TerminalConnection._is_terminal == TRUE)
            return NULL;
        // Signature?
        if (arg2 != 1234)
            return NULL;
        p->TerminalConnection.Connectors[0] = -1;
        p->TerminalConnection.Connectors[1] = -1;
        p->TerminalConnection._is_terminal = TRUE;
        return NULL;
    }

// ----------------------------------
// 902
// Get the file descriptor for a given connector
// #todo: Create a worker for this.
// Terminals and its childs can call this service.
// Normally this is called by the child after 
// the father call the clone service that stablishes the connection.
// Only a terminal can create connectors. So it needs to 
// set itself as a terminal before calling the clone().
// return: 
// NULL = fail.

    int conn_fd = 0;

    if (number == 902)
    {
        if (p->TerminalConnection._is_terminal == TRUE || 
            p->TerminalConnection._is_child_of_terminal == TRUE )
        {
            // Get the first connector
            if (arg2 == 0)
            {
                conn_fd = (int) p->TerminalConnection.Connectors[0];
                if (conn_fd < 0)
                    return NULL;
                if (conn_fd < 3)
                    return NULL;
                // 31 is the socket.
                if (conn_fd >= 30)
                    return NULL;
                return (void*) (conn_fd & 0xFF);
            }
            // Get the second connector
            if (arg2 == 1)
            {
                conn_fd = (int) p->TerminalConnection.Connectors[1];
                if (conn_fd < 0)
                    return NULL;
                if (conn_fd < 3)
                    return NULL;
                // 31 is the socket.
                if (conn_fd >= 30)
                    return NULL;
                return (void*) (conn_fd & 0xFF);
            }
            // Fail. Invalid connector number.
            return NULL;
        }
        // Fail
        return NULL;
    }


// Counter
    // __default_syscall_counter++;

// Cleaning the flag
    // t->flags &= ~TF_IN_SYSCALL;

    return NULL;
}

