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


void keDie(void);
void keSoftDie(void);
int keReboot(void);

unsigned long keGetSystemMetrics(int index);

int keIsQemu(void);

int keCloseInitProcess(void);

// Wrapper
struct te_d *keCreateProcess ( 
    struct cgroup_d *cg,
    unsigned long base_address, 
    unsigned long priority, 
    ppid_t ppid, 
    const char *name, 
    unsigned int cpl,
    unsigned long pml4_va,
    unsigned long pdpt0_va,
    unsigned long pd0_va,
    personality_t personality );

// Wrapper
struct thread_d *keCreateThread ( 
    thread_type_t thread_type,
    struct cgroup_d  *cg,
    unsigned long init_rip, 
    unsigned long init_stack, 
    ppid_t pid, 
    const char *name,
    unsigned int cpl );

// Called by main to execute the first process
int ke_x64ExecuteInitialProcess(int cpu_id);

int sinitInitialize(int phase);



#endif   

