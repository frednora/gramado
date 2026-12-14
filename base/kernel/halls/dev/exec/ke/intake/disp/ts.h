// ts.h 
// Context switch support.
// Created Fred Nora.

#ifndef __DISP_TS_H
#define __DISP_TS_H    1



struct taskswitch_info_d 
{
    int initialized;

// Preemption disabled or not
    int task_switch_status;
    // ...
};

// ------------------------

int get_taskswitch_status(void);
void set_taskswitch_status(int status);

void taskswitch_lock(void);
void taskswitch_unlock(void);

void preempt_disable(void);
void preempt_enable(void);

void tsCallExtraRoutines(void);

// Main task switching routine
// Called by irq0_TIMER() int pit.c.
// See also: hw2.asm

unsigned long tsThreadSwitch(void);

//
// $
// INITIALIZATION
//

int init_ts(void);

#endif    

