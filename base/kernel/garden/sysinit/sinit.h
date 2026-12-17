// sinit.h
// Created by Fred Nora

#ifndef __HALLS_X64INIT_H
#define __HALLS_X64INIT_H    1

// x86_64 Initialization. (Main routine)
// see: x64init.c
int I_x64_initialize(void);

// ::(3)
// see: x64init.c

int I_x64CreateKernelProcess(void);
int I_x64CreateInitialProcess(void);
void I_x64ExecuteInitialProcess(int cpu_id);



struct sinit_info_d 
{
    int initialized;
    unsigned long processes_created;
    unsigned long threads_created;
    // ...
};
extern struct sinit_info_d SInitInfo;


extern unsigned long KernelImage_Size;
extern unsigned long KernelImage_CODE_Size;
extern unsigned long KernelImage_RODATA_Size;
extern unsigned long KernelImage_DATA_Size;
extern unsigned long KernelImage_BSS_Size;


int sinitInitialize(int phase);

#endif   

