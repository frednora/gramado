// gramdef.h
// Canonical definitions for Gramado Kernel.
// Created by Fred Nora

#ifndef __GRAMDEF_H
#define __GRAMDEF_H    1

// Thread
typedef int  tid_t;   // Thread ID
typedef int  tgid_t;  // Thread group ID 

// Thread Environment - (aka process)
typedef int  pid_t;   // Process ID (aka Thread Environment ID)
typedef int  pgid_t;  // Process group ID
typedef int  ppid_t;  // parent process ID

// User
typedef int  uid_t;
typedef int  gid_t;


#endif   

