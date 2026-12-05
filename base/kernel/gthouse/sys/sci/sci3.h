// sci3.h
// The definitions for the syscall numbers.
// Created by Fred Nora

#ifndef __SCI_SCI3_H
#define __SCI_SCI3_H    1

#define SCI3_NULL  SCI_NULL


void *sci3 ( 
    unsigned long number, 
    unsigned long arg2, 
    unsigned long arg3, 
    unsigned long arg4 );


#endif   


