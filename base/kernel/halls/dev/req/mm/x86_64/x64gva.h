// x64gva.h
// Virtual memory overview.
// Global virtual addresses.
// Created by Fred Nora.

// #todo
//
// ---- LIMITATIONS ----
// With a single PML4 entry, a single PDPT entry and one PD, 
// your whole virtual address space is 0x00000000 to 0x3FFFFFFF.
//
// How to grow later: 
// Point PDPT entries 1 to 3 at new 4KB PDs. 
// Each one adds another 1GB of virtual space, up to 4GB.
//

// #ps:
// Each level covers a fixed amount: 
// a PML4 entry 512 GB, 
// a PDPT entry   1 GB, 
// a PD   entry   2 MB, and 
// a PT   entry   4 KB.

// Possibilities to expand virtual memory:
//
// 1 - Add more PDPT entries (easiest). 
//     Stay in PML4 entry 0 and fill PDPT entries 1, 2 and 3 with new 4 KB PDs, 
//     each mapped with 2 MB pages.
//
// 2 - Kernel in the top 2 GB (PML4 entry 511, PDPT entry 510). 
//     This gives the address 0xFFFFFFFF80000000, which is the usual 
//     higher-half kernel.
//
// 3 - Direct map of physical memory (for example PML4 entry 256, at 0xFFFF800000000000). 
//     All RAM is mapped at a fixed offset, so converting a physical address to a virtual one 
//     is pa + base. That removes most hand-picked aliases (tables, frame table, pools) and 
//     lets you use 1 GB pages if CPUID supports them. Linux works this way.
// 



#ifndef __MM_GVA_H
#define __MM_GVA_H    1

// #todo
// Tem um monte de endereços usados no início da 
// memoria virtual do kernel. Mas acontece que esses
// endereços são os mesmos para físico e virtual.
// então precisamos estar concordância com os endereços
// encontrados em gpa.h 

// mbr and vbr
#define MBR_ADDRESS_VA    0x600  
#define VOLUME1_VBR_ADDRESS_VA   (MBR_ADDRESS_VA + 0x200) 
#define VOLUME2_VBR_ADDRESS_VA   (MBR_ADDRESS_VA + 0x200) 


/*
 #bugbug
 # very important
 The function get_table_pointer_va() uses the address 0x1000 as base address 
 for a set of tables. These tables are been overlayed by the AP's trampoline code or/and 
 exceeding its limits.

 See:
 + get_table_pointer_va() in paging.c 
 + ____DANGER_TABLE_POINTER_HEAP_BASE in x64gpa.h 

*/

// See: x64gpa.h because the it has 1:1 identity for the first mega.


// fat
//Podemos alocar memória para isso, liberando esse espaço?
#define VOLUME1_FAT_ADDRESS_VA   0x00030000 
#define VOLUME2_FAT_ADDRESS_VA   0x00030000

// rootdir
//Podemos alocar memória para isso, liberando esse espaço?
#define VOLUME1_ROOTDIR_ADDRESS_VA  0x00070000 
#define VOLUME2_ROOTDIR_ADDRESS_VA  0x00070000 


// #
// There is no default address for the data area.


// Isso porque endereços físicos e virtuais são igual para
// baixo de 1 mb.
#define KERNEL_PML4_VA 0x000000000009C000


// ==============================================================


//
// Main regions
//

//
// Kernel area -----------------------------------------
//

// See: pages.c
#define RING0AREA_VA    0

//
// User area -------------------------------------------
//

// O processo init foi carregado na marca de 
// 32MB fisico e 2MB virtual, entao devemos deixar 
// esse espaço fisico para o processo init.
#define RING3AREA_VA    0x0000000000200000
// 0x00201000 Entrypoint
// 0x003FFFF0 Stack 

// Isso será usado por todos os processos em ring3
// no ambiente do sistema principal.
#define FLOWERTHREAD_BASE        0x00200000  // base
#define FLOWERTHREAD_ENTRYPOINT  0x00201000  // entry point
// Stack do processo em ring3.
// Lembre-se que o processo vai precisa de um heap.
#define FLOWERTHREAD_STACK       0x003FFFF0  // stack 



// 
// HEAPPOOL
//

#define HEAPPOOL_BASE_VA    0x00400000


// #bugbug
// Our pool can't grow too much and overlay our table pool

//
// Warning:
// Here we have big not used espace of virtual address.
//

#define PERMANENT_TABLE_POOL_VA  0x04000000 

//
// Warning:
// Here we have big not used espace of virtual address.
//


// 0x10000000 - 256mb mark

//
// mod0 addresses
//

#define MOD0_BASE_ADDRESS_VA  0x10000000
#define MOD0_ENTRYPOINT_VA    0x10001000


// 0x20000000 - 512mb mark

// #test
// The va for the new backbuffer
#define NEW_BACKBUFFER_VA  0x20000000


//
// Kernel image -----------------------------------------
//

// 768MB mark (VA)
// The start of the kernel image virtual address.
#define KERNELIMAGE_VA  0x0000000030000000

// Entry point: Start of kernel text.
#define KERNELIMAGE_ENTRYPOINT_VA  (KERNELIMAGE_VA + 0x1000)

//
// heap and stack  (va)
//

//
// Kernel heap -----------------------------------------
//

// #obs:
// Estamos usando uma área dentro dos 2MB alocados
// pelo boot loader para o kernel.
// No momento da configuração do heap e da stack
// ainda estamos usando o mapeamento feito pelo boot loader. 

// heap
// 768MB + 1MB mark (VA)
// size = 0xD0000
#define KERNEL_HEAP_START  0x30100000 
#define KERNEL_HEAP_END    0x301D0000
#define KERNEL_HEAP_SIZE   (KERNEL_HEAP_END - KERNEL_HEAP_START)

// Tem um espaço perdido para evitar colisão?

//
// Kernel stack -----------------------------------------
//

// stack
// 768MB + 1MB + E0000 mark (VA)
#define KERNEL_STACK_END    0x301E0000
#define KERNEL_STACK_START  0x301FFFF0 
#define KERNEL_STACK_SIZE   (KERNEL_STACK_START-KERNEL_STACK_END)


//
// Front buffer (LFB) -------------------------------------
//

// Frontbuffer
// Linear Frame Buffer (LFB) provided by the VESA BIOS Extensions (VBE).
// FRONTBUFFER_VA is the Linear Frame Buffer (LFB)
// provided by VESA BIOS Extensions (VBE).
// This is the virtual alias for the physical LFB base
// reported in the VBE mode info block.
// FRONTBUFFER_VA (VESA LFB) is intentionally user-accessible.
// Trade-off: ring3 apps can scribble on the screen (visual glitches only).
// Future: restrict to display server or move to kernel-only compositing.
// Map with Write-Combining (WC) if supported, else Uncacheable (UC).
// Always NX (non-executable)
// 768MB + 2MB mark (VA)

#define FRONTBUFFER_VA  0x0000000030200000

//
// Backbuffer (RAM) ----------------------------------
//

// 768MB + 4MB mark (VA)
// Alias
// Backbuffer
// Endereço virtual padrão para o BackBuffer. (buffer1)
// 768MB + 4MB mark (VA)
//#define BACKBUFFER_VA   0x0000000030400000

// #bugbug
// We only have 2MB of backbuffer

//
// Paged pool --------------------------------
//


// 768MB + 6MB mark (VA)
// 2mb só da pra 512 páginas.
#define PAGEDPOOL_VA    0x0000000030600000

//
// Heap pool -------------------------------------
//

// 768MB + 8MB mark (VA)
// pequeno pool usado pra alocar heaps.
#define HEAPPOOL_VA     0x0000000030800000

//
// Extra heaps 1,2 and 3. ---------------------------
//

// 768MB + 10MB mark (VA)
// see: __initialize_extraheap1() in pages.c.
#define EXTRAHEAP1_VA   0x0000000030A00000

// 768MB + 12MB mark (VA)
// First part of a slab allocator.
// see: __initialize_extraheap2() in pages.c.
#define EXTRAHEAP2_VA   0x0000000030C00000

// 768MB + 14MB mark (VA)
// Second part of a slab allocator.
// see: __initialize_extraheap3() in pages.c.
#define EXTRAHEAP3_VA   0x0000000030E00000

//-------------

// #
// There are some free virtual addresses here


// -----------------------------------
// free :)
// 768MB + 16MB mark (VA)
// 0x0000000031000000

//
// =============================================================
// Device regions (driver‑reserved virtual slots)
// =============================================================
//

// Notes:
// Device slots (BAR mappings): 
// RW, NX, UC or WC depending on device 
// (NIC BARs typically UC; framebuffers often WC).

// -----------------------------------
// Intel E1000 NIC BAR mapping
// “Driver‑reserved VA; 
// mapped at runtime to PCI BAR physical address. Use UC, NX.”
// #todo: Maybe NIC INTEL to another place
// with all the other devices.
// 768MB + 18MB mark (VA)
#define NIC_INTEL_E1000_VA  0x0000000031200000


//
// =============================================================
// MMIO regions (hardware registers mapped uncached, NX)
// =============================================================
//

// MMIO registers: RW, NX, UC, 4 KB pages (no large pages).

// -----------------------------------
// Local APIC registers
// MMIO registers: RW, NX, UC, 4 KB pages (no large pages).
// 768MB + 20MB mark (VA)
#define LAPIC_VA            0x0000000031400000

// -----------------------------------
// I/O APIC registers
// MMIO registers: RW, NX, UC, 4 KB pages (no large pages).
// 768MB + 22MB mark (VA)
#define IOAPIC_VA           0x0000000031600000

// -----------------------------------
// ACPI tables (RSDT/XSDT, MADT, FADT, etc.)
// 768MB + 24MB mark (VA)
// see: x64smp.c and acpi.c
#define RSDT_VA             0x0000000031800000
#define XSDT_VA             0x0000000031800000
// #todo
// We have more tables for ACPI support.
// MADT FADT

// #
// There are some free virtual addresses here

#define AHCI_CONTROLLER_VA    0x0000000034000000

// #test
// Sequence of 2MB shared usermode canvases
#define SHBUFFER_BASE_VA    0x0000000036000000


//--------------------------------------------

#endif    

