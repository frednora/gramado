// shell.c
// Embedded kernel console. (emergency shell)
// ring 0. Inside kernel image.
// Created by Fred Nora.

#include <kernel.h>


static void __do_user(void);
static void __setup_minimal_ring0_thread(void);
static void __setup_boot_mode(char mode);

// ====================================

// Process 'user' command.
// Print info into the kernel console.
static void __do_user(void)
{
    int IsSuper = FALSE;
    int id = -1;

    if ((void*) CurrentUser == NULL)
        return;
    if (CurrentUser->magic != 1234)
        return;
    if (CurrentUser->initialized != TRUE){
        return;
    }
    id = CurrentUser->userId;

// Print the username.
    printk("Username: {%s}\n",CurrentUser->__username);

// Is it really the current user?
// Is it the super user?
    if (id == current_user)
    {
        IsSuper = is_superuser(); 
        if (IsSuper == TRUE)
            printk("It's super\n");
    }
}

// == Idle thread in ring 0  ===============
// #suspended
// #test
// #bugbug
// This thread will start to run at the moment when
// the init process enable the interrupts.
static void __EarlyRing0IdleThread(void);
static void __EarlyRing0IdleThread(void)
{

    //asm (" int $3 ");

    //printk("");  //fail

    //debug_print ("__EarlyRing0IdleThread: w h\n");

    /*
    unsigned long deviceWidth  = (unsigned long) screenGetWidth();
    unsigned long deviceHeight = (unsigned long) screenGetHeight();
    if ( deviceWidth == 0 || deviceHeight == 0 )
    {
        debug_print ("__EarlyRing0IdleThread: w h\n");
        panic       ("__EarlyRing0IdleThread: w h\n");
    }
    */
//Loop:

    // frontbuffer_draw_rectangle( 0, 0, 16, 16, COLOR_WHITE, 0 );

    // acende
    //backbuffer_draw_rectangle( 0, 0, deviceWidth, 28, COLOR_KERNEL_BACKGROUND );
    //wink_draw_string(8,8,COLOR_YELLOW," Gramado Operating System ");
    //refresh_screen();

    asm (" cli ");
    printk("ring 0 thread <<<< \n");
    asm (" sti ");

// #test
// The thread run the whole quantum
// But it is not doing the transition to the next thread,
// that probably is a ring 3 thread and we need to fix the
// size of the stack frame in this transition from r0 to r3 thread.

    // asm (" int $3 ");

// relax
    //asm (" sti ");
    //asm (" int $3 ");
    //asm (" hlt ");

// apaga
    //backbuffer_draw_rectangle( 0, 0, deviceWidth, 28, COLOR_KERNEL_BACKGROUND );
    //backbuffer_draw_rectangle( 0, 0, deviceWidth, deviceHeight, COLOR_KERNEL_BACKGROUND );  //#bug
    //refresh_screen();

Loop:
    asm (" hlt ");
    goto Loop;
}

// Minimal ring 0 thread example
static void __setup_minimal_ring0_thread(void)
{
    pid_t current_pid = 0;
    unsigned long entry_point = (unsigned long) &__EarlyRing0IdleThread;
    unsigned long stack_base = (unsigned long) kmalloc(4096);
    if (stack_base == 0){
        panic("stack_base");
    }
    unsigned long stack_start = (stack_base + 4096);


    printk("__setup_minimal_ring0_thread: entrypoint %x\n", entry_point);

// #ps
// Maybe it's mandatory to use the current PID,
// or we can cause some problem with the address space of the thread.
    current_pid = (pid_t) get_current_pid();
    if (current_pid < 0 || current_pid >= PROCESS_COUNT_MAX) {
        panic("Failed to get current PID");
    }


    struct thread_d *t = 
        create_thread (
            THREAD_TYPE_SYSTEM,  // type
            NULL,                // cgroup
            entry_point,         // initial RIP
            stack_start,         // initial RSP (top of stack)
            current_pid,         // owner PID (0 for kernel)
            "ring0-worker",      // thread name
            RING0                // CPL = 0 (kernel mode)
        );

    if ((void*)t == NULL) {
        printk("Failed to create ring0 thread\n");
        return;
    }

    // Mark it ready to run
    thread_select_for_execution(t);

    // #debug
    //printk("entry_point:  %x \n",entry_point);
    //printk("RING0_RSP: %x \n",(stack_base + 4096));
    //while(1){}
}


// Worker for boot mode commands
static void __setup_boot_mode(char mode)
{
    char cnf_buffer[512];

    if (mode != 'M' && mode != 'S') {
        printk("Invalid boot mode\n");
        return;
    }

    memset(cnf_buffer, 0, sizeof(cnf_buffer));
    cnf_buffer[0] = mode;   // 'M' = Show menu, 'S' = Skip menu
    memcpy(&cnf_buffer[1], "CNF", 3);  // Signature

    // Save metafile to sectors 2 and 3
    fs_store_boot_metafile(cnf_buffer, 1, 1);
    fs_store_boot_metafile(cnf_buffer, 2, 1);

    if (mode == 'M')
        printk("Setting boot mode: SHOW MENU\n");
    else
        printk("Setting boot mode: SKIP MENU\n");
}

/*
 * sys_change_boot_menu_option()
 *
 * System call wrapper to change the boot menu option.
 * Receives one of two values as parameter:
 *   1000 → set boot mode to SHOW MENU ('M')
 *   1001 → set boot mode to SKIP MENU ('S')
 *
 * Internally delegates to __setup_boot_mode() to update
 * the boot metafile and persist the configuration.
 *
 * Returns 0 on success, -1 on invalid parameter.
 */

unsigned long sys_change_boot_menu_option(unsigned long value)
{
    switch (value) {
        case 1000:  // Show menu
            __setup_boot_mode('M');
            break;

        case 1001:  // Skip menu
            __setup_boot_mode('S');
            break;

        default:
            // Invalid parameter
            return (unsigned long) -1;
    };

    return 0; // success
}


// Parse command line.
// #ps: Normally this is called by the ibroker in ibroker.c
int shellParseCommandLine(char *cmdline_address, size_t buffer_size)
{

// Pointer for the cmdline. 
// Normally it is prompt[]. But it can be invoked by the 
// gprot protocol from the network layer.
    char *cmdline = (char *) cmdline_address;

    int status=0;
    int fpu_status = -1;
    unsigned long LongValue = 0;

    //debug_print("consoleCompareStrings: \n");
    printk("\n");

    if ((void*) cmdline == NULL){
        printk("Invalid cmdline\n");
        goto exit_cmp;
    }
    if (buffer_size <= 0){
        printk("Invalid buffer_size\n");
        goto exit_cmp;
    }

// ==================

// about: 
// Print banner but do not clear the screen (FALSE).
    if ( gramado_strncmp( cmdline, "about", 5 ) == 0 )
    {
        wink_show_banner(FALSE);
        printk("The kernel console\n");

        //console_test_escape_sequences();

        goto exit_cmp;
    }


//
// Update metafile for boot configuration.
//

//Command parsing:
// boot-m → sets metafile to "M" (show menu).
// boot-s → sets metafile to "S" (skip menu).

// Temporary buffer for metafile
    // char cnf_buffer[512];

// boot-m:
// Save 'M' (Show menu)
    if (gramado_strncmp(cmdline, "boot-m", 6) == 0)
    {
        /*
        printk("Setting boot mode: SHOW MENU\n");
        memset(cnf_buffer, 0, 512);
        cnf_buffer[0] = 'M';  // Boot mode
        memcpy(&cnf_buffer[1], "CNF", 3);  // Signature
        fs_store_boot_metafile(cnf_buffer, 1, 1);  // Save to sector 2
        fs_store_boot_metafile(cnf_buffer, 2, 1);  // Save to sector 3
        */

        __setup_boot_mode('M');
        goto exit_cmp;
    }

// boot-s:
// Save 'S' (Skip menu)
    if (gramado_strncmp(cmdline, "boot-s", 6) == 0)
    {
        /*
        printk("Setting boot mode: SKIP MENU\n");
        memset(cnf_buffer, 0, 512);
        cnf_buffer[0] = 'S';  // Boot mode
        memcpy(&cnf_buffer[1], "CNF", 3);  // Signature
        fs_store_boot_metafile(cnf_buffer, 1, 1);  // Save to sector 2
        fs_store_boot_metafile(cnf_buffer, 2, 1);  // Save to sector 3
        */

        __setup_boot_mode('S');
        goto exit_cmp;
    }



// active: Count active threads.
    if ( gramado_strncmp(cmdline,"active",6) == 0){
        LongValue = (unsigned long) sched_count_active_threads();
        printk("Active threads: {%d}\n",LongValue);
        goto exit_cmp;
    }


// smp
// #todo
// Use the structure smp_info 
// to show the information about the smp initialization.
    if ( gramado_strncmp(cmdline, "smp", 3) == 0 )
    {
        //printk("Processor count: {%d}\n", 
            //smp_info.mptable_number_of_processors );

        x64smp_show_info();
        goto exit_cmp;
    }


// Unmask lapic timer.
    if ( gramado_strncmp(cmdline,"timer",5) == 0 )
    {
        // IN: vector number, 1=masked
        //apic_timer_setup_periodic(220,0);
        goto exit_cmp;
    }

// Has syscall support?
    if ( gramado_strncmp(cmdline,"syscall",7) == 0 )
    {
        //probe_if_cpu_has_support_to_syscall();
        initialize_syscall();
        goto exit_cmp;
    }


    if ( gramado_strncmp(cmdline,"intxx",5) == 0 )
    {
        //#test
        //asm (" int $0x80 \n");  // Not allowed from ring 0.
        asm (" int $3 \n");  // Not allowed from ring 0.
        goto exit_cmp;
    }

// mbr:
// see: storage.c
    if ( gramado_strncmp(cmdline,"mbr",3) == 0 ){
        disk_show_mbr_info();
        goto exit_cmp;
    }


//
// Network stuff
//

    if ( gramado_strncmp(cmdline,"test-nic",8) == 0 ){
        network_test_NIC();
        goto exit_cmp;
    }
    // Print ARP table
    if ( gramado_strncmp(cmdline,"arp",3) == 0 ){
        arp_show_table();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline,"test-arp",8) == 0 ){
        network_send_arp_request();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline,"test-arp-2",10) == 0 ){
        network_send_arp_request2();
        goto exit_cmp;
    }

    if (gramado_strncmp(cmdline,"test-tcp",8) == 0)
    {
        test_sending_tcp();
        goto exit_cmp;
    }


    if (gramado_strncmp(cmdline,"udp",3) == 0)
    {
        //#test: Test sender.
        network_test_udp();
        network_test_udp2();
        goto exit_cmp;
    }

    if ( gramado_strncmp(cmdline,"test-udp",8) == 0 ){
        network_test_udp();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline,"test-udp-2",10) == 0 ){
        network_test_udp2();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline,"dhcp",4) == 0 ){
        network_show_dhcp_info();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline,"test-dhcp",9) == 0 ){
        network_initialize_dhcp();
        goto exit_cmp;
    }
    // net: Show network info
    if ( gramado_strncmp(cmdline, "net", 3) == 0 )
    {
        e1000hw_show_info();
        goto exit_cmp;
    }
    // net-on (same as term00)
    if ( gramado_strncmp(cmdline,"net-on",6) == 0 )
    {
        networkUnlock();
        network_initialize_dhcp();
        goto exit_cmp;
    }
    // net-off (same as term00)
    if ( gramado_strncmp(cmdline,"net-off",7) == 0 )
    {
        networkLock();
        goto exit_cmp;
    }
    // conn: List connections
    if ( gramado_strncmp(cmdline,"conn",4) == 0 )
    {
        network_show_connections();
        goto exit_cmp;
    }

// string: Testing string functions.
    if ( gramado_strncmp(cmdline,"string",6) == 0 )
    {
        console_print_indent(4,fg_console);
        console_write_string(fg_console,"This is a string\n");
        console_print_indent(8,fg_console);
        console_write_string(fg_console,"This is another string\n");
        //__respond(fg_console);
        goto exit_cmp;
    }

/*
// #test:
// csi: Test CSI cursor movement and editing commands.
    if ( gramado_strncmp(cmdline,"csi",3) == 0 )
    {
        console_write_string(fg_console, "Testing CSI sequences...\n");

        // Start at a known position
        //__local_gotoxy(10, 10, fg_console);
        console_write_string(fg_console, "X");

        // Cursor Up (A)
        console_write_string(fg_console, "\033[3A");
        console_write_string(fg_console, "A");

        // Cursor Down (B)
        console_write_string(fg_console, "\033[2B");
        console_write_string(fg_console, "B");

        // Cursor Forward (C)
        console_write_string(fg_console, "\033[5C");
        console_write_string(fg_console, "C");

        // Cursor Backward (D)
        console_write_string(fg_console, "\033[3D");
        console_write_string(fg_console, "D");

        // Erase in Line (K)
        console_write_string(fg_console, "\nLine before erase...");
        console_write_string(fg_console, "\033[2K");
        console_write_string(fg_console, "Line erased with CSI 2 K\n");

        // Insert Line (L)
        console_write_string(fg_console, "Line 1\n");
        console_write_string(fg_console, "Line 2\n");
        console_write_string(fg_console, "Line 3\n");
        console_write_string(fg_console, "\033[2A");  // Move up 2
        console_write_string(fg_console, "\033[1L");  // Insert 1 line
        console_write_string(fg_console, "Inserted line above\n");

        // Delete Line (M)
        console_write_string(fg_console, "Line A\n");
        console_write_string(fg_console, "Line B\n");
        console_write_string(fg_console, "Line C\n");
        console_write_string(fg_console, "\033[2A");  // Move up 2
        console_write_string(fg_console, "\033[1M");  // Delete 1 line
        console_write_string(fg_console, "Deleted line above\n");

        console_write_string(fg_console, "\nCSI test complete.\n");

        goto exit_cmp;
    }
*/

// see: mod.c
// Let's test a module that has already been loaded 
// during the kernel initialization phase.

    if ( gramado_strncmp(cmdline, "mod", 3) == 0 )
    {
        test_mod0();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline, "mod0", 4) == 0 )
    {
        test_mod0();
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline, "barn", 4) == 0 )
    {
        test_mod0();
        goto exit_cmp;
    }


// see: kmain.c
    if ( gramado_strncmp(cmdline, "ap-hlt", 6) == 0 ){
        welcome_ap_hlt();
        goto exit_cmp;
    }


// dir:
// List the files in a given directory.
// #ps: fsList() is only working for root at the moment.

    if ( gramado_strncmp(cmdline, "dir", 3) == 0 )
    {
        fsList("[");  // root dir. Same as '/'.
        //fsList("DE");
        //fsList("GRAMADO");
        goto exit_cmp;
    }
    if ( gramado_strncmp(cmdline, "ls", 2) == 0 )
    {
        fsList("/");
        //fsList("DE");
        //fsList("GRAMADO");
        goto exit_cmp;
    }

// Testing vga stuff.
// #
// We already called vga1.bin in ring 3?
// #test
// Notificando o window server que a resolução mudou.
// #todo
// Muidas estruturas aindapossuem valores que estão condizentes
// com a resolução antiga e precisa ser atualizados.

/*
    if ( gramado_strncmp(cmdline,"vga1",4) == 0 ){
        printk ("vga1: This is a work in progress ...\n");
        goto exit_cmp;
    }
*/


// exit: Exit the embedded kernel console.
    if ( gramado_strncmp(cmdline,"exit",4) == 0 ){
        input_exit_kernel_console(); 
        goto exit_cmp;
    }


// disk: Show disk info.
// See: storage.c
    if ( gramado_strncmp( cmdline, "disk", 4 ) == 0 )
    {
        //diskShowCurrentDiskInfo();  // Current disk
        disk_show_info();  // All disks.
        goto exit_cmp;
    }

// ata: Show some disk information.
// See: atainfo.c
    if ( gramado_strncmp( cmdline, "ata", 3 ) == 0 )
    {
        //printk("ATA controller information:\n");
        //ata_show_ata_controller_info();
        //ata_show_ide_info();
        //ata_show_device_list_info();
        ata_show_ata_info_for_boot_disk();
        printk("Number of sectors in boot disk: {%d}\n",
            gNumberOfSectorsInBootDisk );
        goto exit_cmp;
    }

// volume: Show some volume information.
    if ( gramado_strncmp(cmdline,"volume",6) == 0 )
    {
        volume_show_info();
        goto exit_cmp;
    }
// #test
// Get volume label from the first entry.
// see: fat16.c
    if ( gramado_strncmp(cmdline,"vol-label",9) == 0 ){
        test_fat16_find_volume_info();
        goto exit_cmp;
    }

// device: Device list.
// Show tty devices, pci devices and devices with regular file.
// See: devmgr.c
    if ( gramado_strncmp(cmdline,"device",6) == 0 )
    {
        //printk("\n");
        //printk("Devices:\n");
        //devmgr_show_device_list(0);

        printk("\n");
        printk("Legacy Devices:\n");
        devmgr_show_device_list(ObjectTypeLegacyDevice);

        printk("\n");
        printk("PCI Devices:\n");
        devmgr_show_device_list(ObjectTypePciDevice);

        printk("\n");
        printk("TTY Devices:\n");
        devmgr_show_device_list(ObjectTypeTTY);

        printk("\n");
        printk("Virtual Consoles:\n");
        devmgr_show_device_list(ObjectTypeVirtualConsole);

        //printk("\n");
        //printk("Regular FileDevices:\n");
        //devmgr_show_device_list(ObjectTypeFile);

        // ...

        goto exit_cmp;
    }

// pci:
// See: pciinfo.c
    if ( gramado_strncmp( cmdline, "pci", 3 ) == 0 ){
        printk("~pci:\n");
        pciInfo();
        goto exit_cmp;
    }

// full initialization of PS2 kbd/mouse interface.
    if ( gramado_strncmp( cmdline, "ps2-full", 8) == 0){
        printk("~full ps2 initialization\n");
        DDINIT_ps2();
        goto exit_cmp;
    }


// user:
    if ( gramado_strncmp( cmdline, "user", 4 ) == 0 ){
        __do_user();
        goto exit_cmp;
    }


// cls:
    if ( gramado_strncmp( cmdline, "cls", 3 ) == 0 ){
        console_clear();
        goto exit_cmp;
    }

// console:
    if ( gramado_strncmp( cmdline, "console", 7 ) == 0 )
    {
        printk("Console number: {%d}\n", fg_console);
        goto exit_cmp;
    }

// sched:
    if ( gramado_strncmp( cmdline, "sched", 5 ) == 0 )
    {
        sched_show_info();
        goto exit_cmp;
    }

// cpu: Display cpu info.
// see: x64info.c
    if ( gramado_strncmp( cmdline, "cpu", 3 ) == 0 ){
        x64_info();
        //extra
        if (SchedulerInfo.initialized == TRUE)
            printk("Scheduler policy: %d\n",SchedulerInfo.policy);
        goto exit_cmp;
    }

// display:
    if ( gramado_strncmp( cmdline, "display", 7 ) == 0 )
    {
        bldisp_show_info();  // bl display device
        goto exit_cmp;
    }

// pit: Display PIT info.
    if ( gramado_strncmp( cmdline, "pit", 3 ) == 0 )
    {
        // #todo: Create pitShowInfo() in pit.c.
        printk("Dev freq: %d | Clocks per sec: %d HZ | Period: %d\n",
            PITInfo.dev_freq,
            PITInfo.clocks_per_sec,
            PITInfo.period );
        goto exit_cmp;
    }

// help:
    if ( gramado_strncmp( cmdline, "help", 4 ) == 0 ){
        printk("Commands: about, help, reboot, cpu, memory, ...\n");
        goto exit_cmp;
    }


// gdt: 
// #bugbug: We can't trust in these values yet.

    unsigned long *a;
    unsigned long *b;
    // We have two gdts: EARLY_GDT64 and xxx_gdt;
    // 
    if ( gramado_strncmp( cmdline, "gdt", 3 ) == 0 )
    {
        a = (unsigned long *) &xxx_gdt[0];
        b = (unsigned long *) &xxx_gdt[0] + 32;
        printk("0: %x %x\n",a[0],b[0]);

        a = (unsigned long *) &xxx_gdt[1];
        b = (unsigned long *) &xxx_gdt[1] + 32;
        printk("1: %x %x\n",a[0],b[0]);

        a = (unsigned long *) &xxx_gdt[2];
        b = (unsigned long *) &xxx_gdt[2] + 32;
        printk("2: %x %x\n",a[0],b[0]);

        a = (unsigned long *) &xxx_gdt[3];
        b = (unsigned long *) &xxx_gdt[3] + 32;
        printk("3: %x %x\n",a[0],b[0]);

        a = (unsigned long *) &xxx_gdt[4];
        b = (unsigned long *) &xxx_gdt[4] + 32;
        printk("4: %x %x\n",a[0],b[0]);

        a = (unsigned long *) &xxx_gdt[5];
        b = (unsigned long *) &xxx_gdt[5] + 32;
        printk("5: %x %x\n",a[0],b[0]);

        goto exit_cmp;
    }


// memory:
    if ( gramado_strncmp( cmdline, "memory", 6 ) == 0 ){
        mmShowMemoryInfo();
        goto exit_cmp;
    }

// mm1: 
// Show paged memory list.
// #todo: Explain it better.
// IN: max index.
    if ( gramado_strncmp(cmdline,"mm1",3) == 0 ){
        mmShowPagedMemoryList(512); 
        goto exit_cmp;
    }

// mm2: 
// Show the blocks allocated by the kernel allocator.
// It's inside the kernel heap.
// #todo: Explain it better.
    if ( gramado_strncmp(cmdline,"mm2",3) == 0 ){
        mmShowMemoryBlocksForTheKernelAllocator(); 
        goto exit_cmp;
    }

// Simple test for heap allocation, free, and reuse.
// Allocates memory, frees it, and reuses it in a loop.
    if ( gramado_strncmp(cmdline,"mm-reuse",8) == 0 ){

        // Test heap reuse
        test_heap_reuse();

        // Debug print heap state
        // mmblock_debug_print();

        // Testing the %p format specifier.
        // printk("mm-reuse: Pointer: {%p}\n",cmdline);
        goto exit_cmp;
    }

    //char *mm256a  = (char *) 0x10000000;  // 256mb mark
    //char *mm256b  = (char *) 0x10800000;  // 

    char *mm512a  = (char *) 0x20000000;  // 512mb mark
    char *mm512b  = (char *) 0x20800000;  // 

    // #caution: 
    // 768mb mark (kernel image and kernel stuff)
    //char *mm768  = (char *) 0x30000000;  
    if ( gramado_strncmp(cmdline,"mm256",5) == 0 )
    {
        if (CONFIG_TEST_MMBLOCK00 != 1)
            goto exit_cmp;

        // 1) 256mb mark
        //mm256a[8] = '1';
        //if (mm256a[8] == '1')
            //printk("mm256a: 1 ok\n");

        // 
        //mm256b[8] = '2';
        //if (mm256b[8] == '2')
            //printk("mm256b: 2 ok\n");

        // 1) 512mb mark
        mm512a[8] = '1';
        if (mm512a[8] == '1')
            printk("mm512a: 1 ok\n");

        // 
        mm512b[8] = '2';
        if (mm512b[8] == '2')
            printk("mm512b: 2 ok\n");

        goto exit_cmp;
    }


// #test
// Mapped using 2MB pages
    //char *mm2mb  = (char *) 0x0000000038000000;
    //char *mm2mb  = (char *) 0x000000003E000000;
    //char *mm2mb  = (char *) 0x10800000;
    //char *mm2mb  = (char *) 0x00400000;
    //char *mm2mb  = (char *) 0x0E000000;
    char *mm2mb  = (char *) (0x00400000 + (0x200000 * 99));
    if ( gramado_strncmp(cmdline,"mm2mb",5) == 0 )
    {
        mm2mb[8] = '2';
        if (mm2mb[8] == '2')
            printk("mm2mb: 2 ok\n");

        // ...

        goto exit_cmp;
    }


// path:
// Test the use of 'pathnames' with multiple levels.
// #test: This test will allocate some pages
// for the buffer where we are gonna load the file.
    if ( gramado_strncmp(cmdline,"path",4) == 0 ){
        //__test_path();
        goto exit_cmp;
    }

// process:
    if ( gramado_strncmp( cmdline, "process", 7 ) == 0 )
    {
        show_process_information();
        goto exit_cmp;
    }

// thread:
    if ( gramado_strncmp( cmdline, "thread", 6 ) == 0 )
    {
        show_thread_information();
        goto exit_cmp;
    }

// Launch a ring 0 thread
// #bugbug: We're still working to support ring 0 threads.
// See: Flags in config.h

    if ( gramado_strncmp( cmdline, "r0-thread", 9 ) == 0 )
    {
        __setup_minimal_ring0_thread();
        goto exit_cmp;
    }


// Test if some AP put the signature in a given address.
    unsigned char *ap_signature_pointer = 
        (unsigned char *) 0x00029000;  //0x9000;

    if ( gramado_strncmp( cmdline, "ap", 2 ) == 0 )
    {
        if (ap_signature_pointer[0] == 0xA0 && 
            ap_signature_pointer[1] == 0xA0)
        {
            printk("AP is running!\n");
        }
        goto exit_cmp;
    }


// ps2-qemu:
// Testing the full initialization of ps2 interface.
// This is a work in progress.
// See: i8042.c
    if ( gramado_strncmp( cmdline, "ps2-qemu", 8 ) == 0 )
    {
        if (HVInfo.initialized == TRUE){
            if (HVInfo.type == HV_TYPE_TCG)
            {
                printk("#test: PS2 full initialization on qemu\n");
                hv_ps2_full_initialization();
            }
        }
        goto exit_cmp;
    }

// ps2-kvm: Initializze the ps2 support when running on kvm.
// #bugbug
// The initialization is not working on kvm.
    if ( gramado_strncmp( cmdline, "ps2-kvm", 7 ) == 0 )
    {
        printk ("#todo: Initialization not working on kvm\n");
        if (HVInfo.initialized == TRUE){
            if (HVInfo.type == HV_TYPE_TCG){
                //printk("#test: PS2 full initialization on kvm\n");
                //PS2_initialization();
            }
        }
        goto exit_cmp;
    }

// reboot:
    if ( gramado_strncmp( cmdline, "reboot", 6 ) == 0 )
    {
        keReboot();
        goto exit_cmp;
    }
// shutdown:
    if ( gramado_strncmp( cmdline, "shutdown", 8 ) == 0 )
    {
        hal_shutdown_via_qemu();
        goto exit_cmp;
    }

// beep:
    if ( gramado_strncmp( cmdline, "beep", 4 ) == 0 ){
        hal_test_speaker();
        goto exit_cmp;
    }


// tty: Read and write from tty device.
// The console is inside the kernel. The routine will get the fd 1 
// for the current process, that i don't know what process is. 
// But probably fd=1 represents the current console. If we write() into 
// this file it will display the message in the screen. But in our case 
// we're simply getting the tty associated with the file.


    struct tty_d *myTTY00 = (struct tty_d *) &CONSOLE_TTYS[0];
    struct tty_d *myTTY01 = (struct tty_d *) &CONSOLE_TTYS[1];
    if ( gramado_strncmp( cmdline, "tty", 3 ) == 0 )
    {
        // Select the worker,
        // it determines the destination.
        //tty_set_output_worker(myTTY, TTY_OUTPUT_WORKER_FGCONSOLE);
        //tty_set_output_worker(myTTY, TTY_OUTPUT_WORKER_SERIALPORT);

        //tty_write(1,"Hello",5); // failing

        // Raw queue
        //__tty_write (myTTY,"Hello Raw Queue",15);
        //tty_flush_raw_queue(myTTY,fg_console);


        // Console 0
        __tty_write2 (myTTY00,"Hello myTTY00\n",14);
        tty_flush(myTTY00);

        // Console 1
        __tty_write2 (myTTY01,"Hello myTTY01",13);
        tty_flush(myTTY01);

        // TTY associated with the stdout fp.
        // #fail
        //__tty_write2 (stdout->tty,"Hello stdout",12);
        //tty_flush(stdout->tty);

        goto exit_cmp;
    }


// serial: Display serial support info.
// #todo: Only com1 for now.
// But we can get information for all the 4 ports.
    if ( gramado_strncmp( cmdline, "serial", 6 ) == 0 )
    {
        //#todo: Create serialShowInfo in serial.c.
        //#todo: Only com1 for now.
        printk("com1.divisor:       %d\n",
            SerialPortInfo.com1.divisor );
        printk("com1.divisorLoByte: %d\n",
            SerialPortInfo.com1.divisorLoByte );
        printk("com1.divisorHiByte: %d\n",
            SerialPortInfo.com1.divisorHiByte );
        printk("com1.baud_rate:      %d\n",
            SerialPortInfo.com1.baud_rate );
        printk("com1.is_faulty:      %d\n",
            SerialPortInfo.com1.is_faulty );
        goto exit_cmp;
    }

// ========
// close: Sending a MSG_CLOSE messsage to the init thread.
    if ( gramado_strncmp(cmdline,"close",5) == 0 ){
        keCloseInitProcess();
        goto exit_cmp;
    }


// ...

// Invalid command
    printk ("Error: Command not found!\n");

exit_cmp:
    // Nothing
done:
    consolePrompt();
    return 0;
}

/*
 * wink_parse_command()
 *
 * Public API wrapper for shellParseCommandLine().
 * This allows subsystems (e.g. network interface) to feed
 * command strings into the kernel console parser.
 *
 * IN:
 *   cmdline_address → pointer to command string
 *   buffer_size     → length of the buffer
 *
 * OUT:
 *   Returns 0 on success, negative on error.
 */

int wink_parse_command(char *cmdline_address, size_t buffer_size)
{
    if ((void*) cmdline_address == NULL)
        return -1;
    if (buffer_size <= 0)
        return -1;

    return (int) shellParseCommandLine(cmdline_address, buffer_size);
}

