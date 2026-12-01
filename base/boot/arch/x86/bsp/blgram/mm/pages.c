// pages.c
// Pre-mapping some memory regions.
// This is gonna be changed by the base kernel.
// We need this to compile the base kernel 
// against the 0x30000000 virtual address.
// 2015 - Created by Fred Nora.

#include "../bl.h"  

/*
 ==========================================================================
 BOOT-TIME PAGING SETUP
 32-bit boot loader  ->  64-bit kernel
 ==========================================================================

 PURPOSE
 -------
 This code runs in 32-bit protected mode, with paging still OFF.
 It builds a minimal set of 4-level page tables (the format used by the
 64-bit kernel), enables PAE, loads CR3, sets EFER.LME and then jumps to
 assembly code that turns paging on (which activates long mode) and enters
 the 64-bit kernel.
 Because paging is off while we build the tables, every pointer here is
 also the physical address of the table it points to.

 TABLE FORMAT (PAE / long mode)
 ------------------------------
 Every table is exactly 4 KB and holds 512 entries of 8 bytes each.

     Level   Name   One entry covers   Whole table covers
     -----   ----   ----------------   ------------------
       4     PML4   512 GB             256 TB
       3     PDPT   1 GB               512 GB
       2     PD     2 MB               1 GB
       1     PT     4 KB               2 MB

 IMPORTANT: one page table (PT) maps 2 MB (512 entries x 4 KB).
 Older comments in this file talked about 4 MB per table. That was true for
 classic 32-bit paging (1024 entries of 4 bytes), but NOT here.
 The proof is in the layout below: PD entries 384, 385 and 386 are 2 MB
 apart (0x30000000, 0x30200000, 0x30400000).

 ENTRIES ARE WRITTEN AS PAIRS OF 32-BIT WORDS
 --------------------------------------------
 This loader is compiled as 32-bit, so 'unsigned long' is 4 bytes.
 A 64-bit table entry is therefore written as two words:
     table[n*2]     = low  32 bits (physical address + flags)
     table[n*2 + 1] = high 32 bits (always 0: we only use addresses < 4 GB)
 Do not change the type of these pointers without rewriting the indexing.

 ENTRY FLAGS USED
 ----------------
     bit 0  P   present
     bit 1  RW  writable
     bit 2  US  user accessible

     2 = 0b010  RW only, NOT present (used to clear entries)
     3 = 0b011  present | writable, supervisor only
     7 = 0b111  present | writable | user accessible

 No cache bits (PWT/PCD), no PAT, no global bit and no NX bit are used.
 EFER.NXE is not enabled here, so bit 63 must stay 0.

 HIERARCHY BUILT HERE (one single path)
 --------------------------------------

     CR3 --> boot_pml4 (physical 0x00900000)
               [0] --> boot_pdpt (physical 0x00800000)
                         [0] --> boot_pd0 (physical 0x00700000)
                                   [0..511] one PT per entry (when used)

 One PD maps 1 GB, so the virtual space available to this kernel is
 0x00000000 - 0x3FFFFFFF. PD entry number = virtual address / 2 MB.

 WHAT IS MAPPED (virtual -> physical)
 ------------------------------------

   PD    Virtual range           Physical source             Flags  Purpose
   ----  ----------------------  --------------------------  -----  --------
   0     0x00000000-0x001FFFFF   0x00000000 (kernel_address) 3      Identity map
                                                                    of first 2 MB
   1     0x00200000-0x003FFFFF   USER_BASE (user_address)    7      User area
                                                                    (init process)
   2     0x00400000-0x005FFFFF   VM_BASE 0xB8000 (+2 MB)     7      VGA text
                                                                    window
   384   0x30000000-0x301FFFFF   KERNEL_BASE 0x00100000      3      Kernel image,
                                 up to 0x002FFFFF                   heap, stack
   385   0x30200000-0x303FFFFF   g_lbf_pa (VESA LFB)         7      Front buffer
   386   0x30400000-0x305FFFFF   0x01000000 (16 MB)          7      Back buffer
                                                                    (provisional)

 Everything else (PD entries 3..383 and 387..511) is left not present.

 WHERE THE BOOT TABLES LIVE (physical)
 -------------------------------------
     0x00900000   boot_pml4
     0x00800000   boot_pdpt
     0x00700000   boot_pd0
     0x0008F000   ptKM          PT for PD entry 0
     0x0008E000   ptKM2         PT for PD entry 384
     0x0008D000   ptUM          PT for PD entry 1
     0x0008C000   ptVGA         PT for PD entry 2
     0x0008B000   ptLFB         PT for PD entry 385
     0x0008A000   ptBACKBUFFER  PT for PD entry 386
 The three upper tables are at 7, 8 and 9 MB, outside the 2 MB identity map,
 so after paging is on they are reachable only through their physical
 address (the CPU walks them physically; the kernel cannot touch them
 through a virtual address unless it maps them).

 REGISTERS / MSR SEQUENCE
 ------------------------
   1. CR4.PAE = 1               (enable_PAE)
   2. CR3 = boot_pml4           (load_pml4_table)
   3. EFER.LME = 1              (cpuSetMSR 0xC0000080, value 0x100)
   4. CR0.PG = 1                (done later by assembly, see transfer.inc)
   5. far jump to a 64-bit code segment (also in assembly)
 CR3 is loaded while still in 32-bit mode, so boot_pml4 MUST be below 4 GB.

 THINGS TO VERIFY / KNOWN ISSUES
 -------------------------------
 #bugbug (US bit)  boot_pml4[0] and boot_pdpt[0] use flags 3 (no US bit).
   A page is user-accessible only when US = 1 at EVERY level of the walk.
   So the US=1 flags (7) on the PD/PT entries below have no effect in ring 3
   while these boot tables are active. Check that the kernel replaces them
   with tables that have US=1 on the upper levels before running ring 3 code.
 #bugbug (backbuffer)  PD entry 386 maps physical 0x01000000 as the
   backbuffer, but x64gpa.h assigns that same physical range to HEAPPOOL_PA.
   Mark one of them as the owner or move the backbuffer.
 #bugbug (LFB size)  The front buffer window is only 2 MB (one PT). A VESA
   mode larger than 2 MB (for example 1024x768x32 = 3 MB) is not fully
   mapped. The next PD entry (386) is already taken by the backbuffer.
 #bugbug (VA 0x00400000)  Here this address is the VGA window. x64gva.h
   uses 0x00400000 for HEAPPOOL_BASE_VA. The kernel must remap it.
 #todo (user base)  The comment on 'user_address' below says 0x00400000, but
   x64gpa.h places the init process at 32 MB (0x02000000). Check USER_BASE
   in bl.h.
 #todo (cache)  The LFB is mapped with default caching. Write-Combining
   needs the PAT MSR and the PAT/PCD/PWT bits in the leaf entries.
 #todo (low tables)  ptKM..ptBACKBUFFER sit in 0x8A000-0x8F000, inside the
   firmware danger zone described in x64gpa.h.
*/

// ======================================================

// Implemented in assembly (see transfer.inc).
// Enables paging (long mode becomes active), then jumps to the 64-bit kernel.
extern void BlTransferTo64bitKernel(void);

// ======================================================

// Internal helpers
static void load_pml4_table(void *phy_addr);
static void enable_PAE(void);
static void enable_paging(void);

// ======================================================

// Load CR3 with the physical address of the PML4 table.
// We are still in 32-bit mode, so the address must be below 4 GB.
static void load_pml4_table(void *phy_addr)
{
    asm volatile (" movl %0, %%cr3 " :: "r" (phy_addr) );
}

// Enable PAE (Physical Address Extension) in CR4.
// PAE is required for long mode: it switches the page table entries 
// to the 64-bit format used by the tables built below.
static void enable_PAE(void)
{
    asm volatile ( " movl %%cr4, %%eax  \n"
                   " orl $0x20, %%eax   \n"     // Set bit 5 (PAE)
                   " movl %%eax, %%cr4  " :: );
}

// Enable paging (CR0.PG). 
// Assumes we are already in protected mode.
// Currently NOT used: the assembly code does this step, because setting
// CR0.PG with EFER.LME already set is what activates long mode.
static void enable_paging(void)
{
    asm volatile ( " movl %%cr0, %%eax  \n"
                   " orl $0x80000000, %%eax  \n"  // Set bit 31 (PG)
                   " movl %%eax, %%cr0  " :: );
}

// ------------------------------------------------------ 
// SetUpPaging: 
// - Builds the initial page tables for the kernel and a few basic regions.
//   The tables are in the 64-bit format used by the 64-bit kernel.
// - Enables PAE and loads CR3 with the PML4 address.
// - Sets EFER.LME (via MSR) to prepare for long mode.
// - Transfers execution to the 64-bit kernel entry point.
//   This routine does not return.
// Called by bl_main in main.c
// ------------------------------------------------------

void SetUpPaging(void)
{
    register unsigned int i=0;

    // Physical base addresses.
    // Note: these variables are advanced by the loops below
    // (+4096 per page), so they are not valid after each mapping is done.
    unsigned long kernel_address = 0;            // Start of RAM (identity area)
    unsigned long kernel_base    = KERNEL_BASE;  // Kernel image base (0x100000)
    // First physical address of the user area (init process).
    // Mapped at virtual 0x00200000. Value comes from bl.h.
    unsigned long user_address   = USER_BASE;    // User space base (0x00400000)
    unsigned long vga_address    = VM_BASE;      // Legacy VGA text buffer (0x000B8000)
    // Physical address of the VESA Linear Frame Buffer.
    // It was found by the Boot Manager and passed to this loader.
    unsigned long lfb_address    = (unsigned long) g_lbf_pa;    // VESA LFB
    // Physical address used for the (provisional) backbuffer.
    unsigned long buff_address   = (unsigned long) 0x01000000;  // Backbuffer (16 MB mark)

// =====================================
// Page table hierarchy
//
// PML4, PDPT, PD, PT
// PML4 - Page Map Level 4          (512 GB per entry)
// PDPT - Page Directory Pointer    (1 GB per entry)
// PD   - Page Directory            (2 MB per entry)
// PT   - Page Table                (4 KB per entry, 2 MB per table)
//

    // Upper three levels. Physical addresses (paging is still off).
    // Each one is a single 4 KB table.
    unsigned long *boot_pml4 = (unsigned long *) (0x01000000 - 0x00700000);  // level 4 (0x00900000)
    unsigned long *boot_pdpt = (unsigned long *) (0x01000000 - 0x00800000);  // level 3 (0x00800000)
    unsigned long *boot_pd0  = (unsigned long *) (0x01000000 - 0x00900000);  // level 2 (0x00700000)
    // level 1: One page table (PT) for each PD entry that we use.

//
// ---- Page tables ----
//

    // Individual page tables (level 1). 
    // Each one is 4 KB, holds 512 entries and maps 2 MB.
    unsigned long *ptKM =         (unsigned long *) 0x0008F000;  // PD[0]:   first 2 MB (identity)
    unsigned long *ptKM2 =        (unsigned long *) 0x0008E000;  // PD[384]: kernel image
    unsigned long *ptUM =         (unsigned long *) 0x0008D000;  // PD[1]:   user space
    unsigned long *ptVGA =        (unsigned long *) 0x0008C000;  // PD[2]:   VGA text buffer
    unsigned long *ptLFB =        (unsigned long *) 0x0008B000;  // PD[385]: Linear Frame Buffer
    unsigned long *ptBACKBUFFER = (unsigned long *) 0x0008A000;  // PD[386]: Backbuffer
    // ...

//
// ==================================================
//

// Clear levels 4, 3 and 2.
// Every entry becomes 0x00000002 (RW set, Present = 0).
// The high 32-bit word of each 64-bit entry is zero.

// Clear level 4
    for (i=0; i < 512; i++)
    {
        boot_pml4[i*2   ] = (unsigned long) 0 | 2;
        boot_pml4[i*2 +1] = (unsigned long) 0;
    };
// Clear level 3
    for (i=0; i < 512; i++)
    {
        boot_pdpt[i*2   ] = (unsigned long) 0 | 2;
        boot_pdpt[i*2 +1] = (unsigned long) 0;
    };
// Clear level 2
    for (i=0; i < 512; i++)
    {
        boot_pd0[i*2   ] = (unsigned long) 0 | 2;
        boot_pd0[i*2 +1] = (unsigned long) 0;
    };

// ============================

// Link PD into PDPT (entry 0).
// PDPT entry 0 points to the page directory (boot_pd0).
// Flags 3 = present | writable (supervisor only).
// This single PD maps the virtual range 0x00000000 - 0x3FFFFFFF (1 GB).
    boot_pdpt[0*2]   = (unsigned long) &boot_pd0[0];
    boot_pdpt[0*2]   = (unsigned long) boot_pdpt[0*2] | 3;
    boot_pdpt[0*2+1] = 0; 

// Link PDPT into PML4 (entry 0).
// PML4 entry 0 points to the PDPT (boot_pdpt).
// Flags 3 = present | writable (supervisor only).
// This is the only PML4 entry in use; the lower half of the address space
// above 512 GB and the whole upper half are left unmapped.
    boot_pml4[0*2]   = (unsigned long) &boot_pdpt[0];
    boot_pml4[0*2]   = (unsigned long) boot_pml4[0*2] | 3; 
    boot_pml4[0*2+1] = 0; 

// #test: (Remapping)
// Link PDPT into PML4 (entry 511).
// PML4 entry 511 points to the PDPT (boot_pdpt).
// Flags 3 = present | writable (supervisor only).
// This is the only PML4 entry in use; the lower half of the address space
// above 512 GB and the whole upper half are left unmapped.

    //boot_pml4[511*2]   = (unsigned long) &boot_pdpt[0];
    //boot_pml4[511*2]   = (unsigned long) boot_pml4[511*2] | 3; 
    //boot_pml4[511*2+1] = 0; 


//
// PAGE TABLES.
//

// Now we create some page tables and install each one
// as an entry of the page directory 'boot_pd0'.
// Pattern used for every region below:
//   1) fill 512 PT entries (physical address | flags), +4 KB each;
//   2) write the PT address + flags into PD entry N.
// Virtual address of PD entry N = N * 2 MB.

// =======================================
// PD entry 0: the first 2 MB.
// Virtual 0x00000000 - 0x001FFFFF  ->  physical 0x00000000 - 0x001FFFFF
Entry_0:

/*
 Kernel mode identity mapping (virtual == physical).

 + Maps the first 2 MB of RAM, supervisor only (flags 3).
 + 'kernel_address' starts at 0 and grows by 4 KB per page.
 + This area contains the legacy low memory (MBR/VBR, boot block, these
   boot page tables, VGA/ROM areas) and the first MB of the kernel image
   at its physical address.

 #important
 This first entry is working. The 1:1 identity is used both here, in the
 boot loader, and later in the kernel. It also keeps this code running
 right after paging is enabled, because the loader executes from this range.
 */

    for (i=0; i < 512; i++)
    {
        ptKM[i*2]   = kernel_address | 3; 
        ptKM[i*2+1] = 0;
        kernel_address = kernel_address + 4096;
    };
    // Create PD entry 0.
    // This maps the first 2 MB of RAM.
    boot_pd0[0*2] = (unsigned long) &ptKM[0];
    boot_pd0[0*2] = boot_pd0[0*2] | 3;    // Attributes: present | writable.
    boot_pd0[0*2+1] = 0;

// =======================================
// PD entry 1: a user mode area.
// Virtual 0x00200000 - 0x003FFFFF  ->  physical USER_BASE .. USER_BASE + 2 MB
// (x64gpa.h places the init process at the 32 MB physical mark.)
Entry_1:

/*
 User mode pages (init process area).

 + Maps 2 MB starting at physical 'user_address' to virtual 0x00200000.
 + Flags 7 = present | writable | user.
 + The virtual address matches RING3AREA_VA in x64gva.h:
     0x00201000  entry point
     0x003FFFF0  stack
 */

    for (i=0; i < 512; i++)
    {
        ptUM[i*2]   = user_address | 7;    // 0b111: present, writable, user.
        ptUM[i*2+1] = 0;
        user_address = user_address + 4096;     // 4096 = 4 KB.
    };
    // Create PD entry 1.
    boot_pd0[1*2]   = (unsigned long) &ptUM[0];
    boot_pd0[1*2]   = (unsigned long) boot_pd0[1*2] | 7;  // Attributes: present | writable | user.
    boot_pd0[1*2+1] = 0; 

// ============================
// PD entry 2: VGA text memory window.
// Virtual 0x00400000 - 0x005FFFFF  ->  physical 0xB8000 .. 0x2B7FFF
Entry_2:

/*
 User mode VGA pages.

 + Maps text-mode video memory (physical 0xB8000) at virtual 0x00400000.
 + Flags 7 = present | writable | user.
 + Only the first 32 KB (0xB8000 - 0xBFFFF) is real text video memory.
   The loop maps a full 2 MB because it is simpler to fill a whole PT.
   The rest of this window is just an alias of other physical memory
   (the BIOS/ROM area and the first RAM megabytes).
 + Old comments said "0xB8000 = 800000 virtual". That is outdated: this is
   PD entry 2, so the virtual address is 2 * 2 MB = 0x00400000.
 */

    for ( i=0; i < 512; i++ )
    {
        ptVGA[i*2]   = vga_address | 7;    // 0b111: present, writable, user.
        ptVGA[i*2+1] = 0;
        vga_address  = vga_address + 4096;       // 4 KB.
    };
    // Create PD entry 2.
    boot_pd0[2*2] = (unsigned long) &ptVGA[0];
    boot_pd0[2*2] = boot_pd0[2*2] | 7;    // Attributes: present | writable | user.
    boot_pd0[2*2+1] = 0; 


// =====================================
// PD entry 384: the kernel image.
// Virtual 0x30000000 - 0x301FFFFF  ->  physical 0x00100000 - 0x002FFFFF
Entry_384:

/*
 Kernel mode pages: kernel image, heap and stack.

 Why entry 384:
   0x30000000 / 2 MB = 384.
   In binary, 0x30000000 has bits 29 and 28 set, so
   PD index (bits 29..21) = 1 1000 0000b = 384.
   PDPT index (bits 38..30) = 0 and PML4 index (bits 47..39) = 0,
   which is why a single PML4 entry, PDPT entry and PD are enough.

 + Maps 2 MB starting at physical 'kernel_base' (0x00100000, the 1 MB mark)
   to virtual 0x30000000. Supervisor only (flags 3).
 + The base kernel is compiled to run at virtual 0x30000000
   (entry point 0x30001000, see x64gva.h). That 2 MB window holds:
     0x30000000  kernel image
     0x30100000  kernel heap  (physical 0x00200000)
     0x301E0000  kernel stack (physical 0x002E0000)
 + Old comments mentioned 0xC0000000 and PD entry 768. That came from an
   earlier 32-bit layout and no longer applies.
 */

    for ( i=0; i < 512; i++ )
    {
        ptKM2[i*2]   = kernel_base | 3;     // 0b011: present, writable.
        ptKM2[i*2+1] = 0;
        kernel_base  = kernel_base + 4096;  // 4 KB
    };
    // Create PD entry 384.
    boot_pd0[384*2] = (unsigned long) &ptKM2[0];
    boot_pd0[384*2] = (unsigned long) boot_pd0[384*2] | 3;    // Attributes: present | writable.
    boot_pd0[384*2+1] = 0;

//===========================================
// PD entry 385: front buffer (VESA LFB).
// Virtual 0x30200000 - 0x303FFFFF  ->  physical lfb_address .. + 2 MB
Entry_385:

/*
 User mode LFB pages.

 + The Boot Manager set up the VESA mode and found the physical address
   of the Linear Frame Buffer. It passed that address to this loader
   (g_lbf_pa).
 + Maps 2 MB starting at that physical address to virtual 0x30200000
   (FRONTBUFFER_VA in x64gva.h). Flags 7 = present | writable | user.
 + Limit: this window is only 2 MB. A video mode that needs more memory
   is only partly mapped.
 + The mapping uses default caching. Write-Combining is not configured.
 + Old comments mentioned 0xC0400000 and PD entry 769. Outdated.
 */

    for ( i=0; i < 512; i++ )
    {
        ptLFB[i*2]   = lfb_address | 7;     // 0b111: present, writable, user.
        ptLFB[i*2+1] = 0;
        lfb_address  = lfb_address + 4096;  // 4 KB
    };
    // Create PD entry 385.
    boot_pd0[385*2] = (unsigned long) &ptLFB[0];
    boot_pd0[385*2] = boot_pd0[385*2] | 7;    // Attributes: present | writable | user.
    boot_pd0[385*2+1] = 0; 

// ===================================================
// PD entry 386: backbuffer.
// Virtual 0x30400000 - 0x305FFFFF  ->  physical 0x01000000 - 0x011FFFFF
Entry_386:

/*
 User mode BUFFER1 pages (backbuffer).

 + This is the RAM buffer that is drawn first and then copied
   to the LFB.
 + Maps 2 MB starting at physical 'buff_address' (0x01000000, the 16 MB
   mark) to virtual 0x30400000. Flags 7 = present | writable | user.
 + The physical address is provisional. x64gpa.h gives the same
   physical range to HEAPPOOL_PA, so one of them must change.
 + Old comments mentioned 0xC0800000 and PD entry 770. Outdated.
 */

    for ( i=0; i < 512; i++ )
    {
        ptBACKBUFFER[i*2] = buff_address | 7;    // 0b111: present, writable, user.
        ptBACKBUFFER[i*2+1] = 0;
        buff_address    = buff_address + 4096;       // 4 KB.
    };
    // Create PD entry 386.
    boot_pd0[386*2] = (unsigned long) &ptBACKBUFFER[0];
    boot_pd0[386*2] = (unsigned long) boot_pd0[386*2] | 7;    // Attributes: present | writable | user.
    boot_pd0[386*2+1] = 0;

// Breakpoint (debug)
    //printf ("SetUpPaging: tables done\n");
    //refresh_screen();
    //while(1){}

// ==============================================

    // __asm__ __volatile__("cli");

//
// PAE
//

    // Enable PAE (CR4 bit 5). Required before long mode.
    enable_PAE();

//
// CR3
//

    // Load CR3 with the physical address of the PML4 (boot_pml4).
    // Must be below 4 GB: we are still in 32-bit mode.
    unsigned long pml4_address = (unsigned long) &boot_pml4[0];
    load_pml4_table( (unsigned long) pml4_address );

//
// MSR
//

    //#debug
    //printf ("SetUpPaging: cpuSetMSR\n");
    //refresh_screen();

    //int msrStatus = FALSE;
    //msrStatus = cpuHasMSR();

    // Enable Long Mode via EFER.LME (MSR 0xC0000080, bit 8 = 0x100).
    // Long mode is not active yet: it becomes active (LMA) only when
    // paging is enabled, which the assembly code does next.
    //IN: MSR, LO, HI
    cpuSetMSR( 0xC0000080, 0x100, 0 );

// In this case we would also enable SYSCALL/SYSRET (EFER.SCE, bit 0).
// #ok: Tested in qemu
    //cpuSetMSR( 0xC0000080, 0x101, 0 );

    //refresh_screen();
    //while(1){}

// Enable paging.
    //printf ("SetUpPaging: enable_paging\n");
    //refresh_screen();

// #important:
// We postpone this step. The assembly code does it,
// because once paging is enabled the CPU enters long mode and the next
// instructions must be 64-bit code.
    // enable_paging();

// #bugbug
// We cannot call any routine before the registers are configured
// by the assembly code.

// We will try to test this when we jump to the kernel.
    //unsigned long *fb = (unsigned long *) 0xC0400000; 
    //fb[0] = 0xFF00FF;

// We cannot call any routine here, only return.
// The registers are messed up.

    //#debug
    //printf ("SetUpPaging: [breakpoint] DONE \n");
    //printf ("SetUpPaging: DONE, returning to assembly in head.s \n");
    //refresh_screen();
    //while(1){}

// Go to kernel.
// Transfer control to the 64-bit kernel entry point.
// The assembly code enables paging (CR0.PG), activating long mode,
// then does a far jump into the 64-bit kernel at virtual 0x30001000.
// See: transfer.inc

    BlTransferTo64bitKernel();

// Hang:
// Not reached.
    while (1){
        asm ("cli ");
        asm ("hlt ");
    };
}

//
// End
//