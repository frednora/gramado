// sci1.h
// The definitions for the syscall numbers.
// Created by Fred Nora

#ifndef __SCI_SCI1_H
#define __SCI_SCI1_H    1

// The handler is sci1().

// This interrupt has no syscalls for now.
// #todo
// Maybe we can use this only to get kernel info.
// Maybe it can be a handle to the ring0 module. MOD0.BIN.

#define SCI1_NULL  SCI_NULL


void *sci1 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 );

#endif   



