// telib.c
// Thread Environment library (Process library)
// Created by Fred Nora.

#include <kernel.h>

/*
static void print_size_bytes_kb(const char *label, unsigned long bytes) {
    unsigned long kb = bytes / 1024;
    printk("%s=%lu Bytes (%lu KB)\n", label, bytes, kb);
}
*/

// Display information about the processes.
// The structures are created inside the kernel's heap using kmalloc.
void show_process_information (void)
{
    struct te_d *p;
    register int i=0;

    printk ("show_process_information:\n");

    for ( i=0; i<PROCESS_COUNT_MAX; i++ )
    {
        p = (void *) teList[i];

        if ( (void *) p != NULL && p->used == TRUE )
        {
            printk("\n");
            printk("=====================================\n");
            printk("__processname2[%s]\n", p->__processname2);
            printk("Process struct at %x, len=%d\n", 
                p, p->processName_len );
            printk("PID=%d PPID=%d \n", p->pid,  p->ppid );
            printk("~Personality={%d}\n", p->personality);
            
            printk("image-base =%x image-size =%d \n", 
                p->Image, p->ImageSize );
            printk("heap-base  =%x heap-size  =%d \n", 
                p->HeapStart,  p->HeapSize );
            
            
            // #bugbug: It's very wrong!
            // See: create_process() in process.c
            //
            //printk("stack-base =%x stack-size =%d \n", 
            //    p->StackStart, p->StackSize );

            //printk("dir-pa=%x dir-va=%x \n", 
            //    p->DirectoryPA, p->DirectoryVA );

            printk("iopl=%d prio=%d state=%d \n", 
                p->rflags_iopl, p->priority, p->state );

            printk("syscalls = { %d }\n", p->syscalls_counter );
            
            printk("allocated memory = { %d Bytes }\n", 
                p->allocated_memory );

            printk("cwd={%s}\n", p->cwd.path);
        }
    // Nothing
    };

    // refresh_screen();
}

// Usado pelo comando "current-process" no shell
void show_currentprocess_info (void)
{
    struct te_d  *cur_te;

    // Get PID for the current process for a given core.
    // IN: core id

    pid_t current_process = (pid_t) get_current_process(0);

    if ( current_process < 0 || 
         current_process >= PROCESS_COUNT_MAX )
    {
        //printk("show_process_information: current_process fail\n");
        return;
    }

// Struct
    cur_te = (void *) teList[current_process];
    if ((void *) cur_te == NULL){
        printk ("show_currentprocess_info: cur_te\n");
        return;
    }
    if (cur_te->magic != 1234)
        return;

    //Index.
    printk ("PID={%d} PPID={%d} UID={%d} GID={%d} \n",
        cur_te->pid, 
        cur_te->ppid, 
        cur_te->primary_token.uid, 
        cur_te->primary_token.gid );

    //Name
    //printk ("Name={%s} \n", cur_te->name_address );
    printk ("Name={%s} \n", cur_te->name );
 
    //Image Address.
    printk ("ImageAddress={%x} \n", cur_te->Image );

    //Directory Address. *IMPORTANTE.
    //printk (">>DirectoryPA={%x} \n", cur_te->DirectoryPA );
    //printk (">>DirectoryVA={%x} \n", cur_te->DirectoryVA );

// Heap and stack.

    printk("HeapStart={%x}  HeapSize={%d KB}  \n", 
        cur_te->HeapStart, cur_te->HeapSize );
    printk("StackStart={%x} StackSize={%d KB} \n", 
        cur_te->StackStart, cur_te->StackSize );

    //...

    // refresh_screen();
}

