// x64spawn.h
// Archtecture dependent routines for spawning a thread.
// Created by Fred Nora

#ifndef __DISP_X86_64_SPAWN_H
#define __DISP_X86_64_SPAWN_H    1


// The spawn routine need to make a eoi
void spawn_set_eoi_state(void);
// The spawn routine do not need to make a eoi
void spawn_reset_eoi_state(void);

void arch_spawn_thread_by_tid(tid_t tid);

#endif 
