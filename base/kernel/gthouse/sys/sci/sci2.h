// sci2.h
// The definitions for the syscall numbers.
// Created by Fred Nora

#ifndef __SCI_SCI2_H
#define __SCI_SCI2_H    1

// The handler is sci2().

#define SCI2_NULL  0


// 1 - Set magic (in kernel console)
// 2 - Get magic (in kernel console)
// 3 - Get system metrics
// 4 - ioctl() handler.
// 5 - Business Logic: fcntl() implementation.

// 18 - Business Logic: read() implementation.
#define SCI2_SYS_READ   18

// 19 - Business Logic: write() implementation.
#define SCI2_SYS_WRITE  19


// 265 - yield
// Business Logic: 
//  + Yield 
//  + Set a flag that this thread will be preempted.
// See: sched/schedi.c

// 266 - sleep
// Business Logic: 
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

// 777 - nice

// 900 - copy process
#define SCI2_COPY_PROCESS  900
// Business Logic: 
// Clona e executa o filho dado o nome do filho.
// O filho inicia sua execução do início da imagem.
// #bugbug: Isso às vezes falha na máquina real.
// #todo: Use more arguments.
// See: clone.c
// IN: file name, parent pid, clone flags.
// OUT: Child's PID.


//
// =========================================================
//


// 300 - 8000 - sys_ioctl()
#define SCI2_SYS_IOCTL  8000

// 301 - 8001 - sys_fcntl()
#define SCI2_SYS_FCNTL  8001

// 302 - Nothing

// 303 - 8003
// Clear the fg console background with a given color.
// Do not change the colors.

// 304 - 8004
// Change the foreground color of the current console.


// ---------------------


// 400 - 10000 - go_set_file_sync
// Configurando sincronização de leitura e escrita em arquivo.
// principalmente socket.
// A estrutura de arquivo contém uma estrutura de sincronização de leitura e escrita.
// #ok: podemos usar ioctl
// See: sys.c

// 401 - 10001 - go_get_file_sync
// Pegando informação sobre sincronização de leitura e escrita de arquivos.
// principalmente para socket.
// A estrutura de arquivo contém uma estrutura de sincronização de leitura e escrita.
// #ok: podemos usar ioctl
// See: sys.c
// IN: fd, request

// Global sync - Not used anymore
// 402 - 10002 - go_set_global_sync
// 403 - 10003 - go_get_global_sync
// 404 - 10004 - go_create_new_sync
// 405 - 10005 - go_get_saved_sync

// Sync in file.
// 406 - 10006 - go_set_file_sync
// 407 - 10007 - go_get_file_sync

// 408 - 10008
// Save FAT cache into the disk.
// FAT cache.
// This is the FAT cache for the system disk.
// The boot partition.

// 409 - nothing

// 410 - 10010 - GetCurrentTID
// Get the tid of the current thread.

// -----------------------------
// 411 - 10011
// Set the foreground thread given it's tid.
// #todo: We need a method for that.
// IN: arg2=tid.

// 412 - 
// Lose the input focus.

// 413 -
// Delegate a second stdin reader for the foreground thread.
// Only the foreground thread can change this.

// 414 -
// This thread will not be setted as foreground thread.
// The terminal wants that the shell do not receive input,
// because the input needs to stay with the terminal.

// 420 - 10020 - get GRAMADO_PID_INIT
// 421 - 10021 - get INIT_TID

// ==================================================

// 500 - Nothing

// 501 - 22001 - Set network status.
// Lock or unlock the network.
// networkUnlock() and networkLock().

// 502 - 22002 - Get network status.
// networkGetStatus()


// 503 - 22003 - Test some net components.

// 504 - 22004 - Send ARP
// 505 - 22005 - Send ETHERNET
// 506 - 22006 - Send IP
// 507 - 22007 - Send UDP
// 508 - 22008 - Send TCP
// 509 - 22009 - network_send_raw_packet()

// 510 - 22010 - Nothing

// 511 - 22011 - PS2 full initialization
// DDINIT_ps2()

// ==================================================

// 600 - 44000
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


// 601
// Put the thread into the alertable state
// This is necessary for callback to happen

// 610
// Inject a cmdline into the thread structure 
// for sharing it with the child.

// 611
// Read a cmdline from the thread structure.
// Probably shared by the father



#endif   

