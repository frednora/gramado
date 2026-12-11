// spawn.c
// Archtecture independent routines for spawning a thread.
// Created by Fred Nora

#include <kernel.h>


// spawn_thread_by_tid:
// Wrapper: Interface to spawn a thread
void spawn_thread_by_tid(tid_t tid)
{
    PROGRESS("spawn_thread_by_tid:\n");

    if (tid < 0 || tid >= THREAD_COUNT_MAX)
    {
        printk("spawn_thread_by_tid: TID=%d\n", tid);
        keDie();
    }

// Call the archtecture dependent worker
// ex: see: x86_64/x64spawn.c

    arch_spawn_thread_by_tid(tid);

// Not reached
    panic("spawn_thread_by_tid:\n");
}



