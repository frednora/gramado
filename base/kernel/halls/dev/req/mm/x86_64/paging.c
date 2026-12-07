// paging.c
// Paging for x86_64 machines.
// Created by Fred Nora.

// See:
// https://wiki.osdev.org/Paging
// ...

// Paging is a system which allows each process to see 
// a full virtual address space, without actually requiring 
// the full amount of physical memory to be available or present.


// Memory manager.
// It maps the first portions of memory ised by the kernel
// and the init process.
// Routines valid for Intel x64 machines.

/*
pagesInitializePaging():
    This is the main function here. The goal is mapping some 
2MB blocks of memory that is gonna be used by the kernel and 
the init process.

These are static system areas, do not change them.
// va=0          | Ring 0 area.
// va=0x00200000 | Ring 3 area.
// va=0x30000000 | kernel image region.
// va=0x30200000 | Frontbuffer. (LFB)
// va=0x30400000 | Backbuffer.
// va=0x30600000 | Paged pool.
// va=0x30800000 | Heap pool.
// va=0x30A00000 | Extra heap 1. (Used by the kernel module.)
// va=0x30C00000 | Extra heap 2. (Slab allocator)
// va=0x30E00000 | Extra heap 3. (Slab allocator too)

 */

#include <kernel.h>


// #todo:
// pagefile.sys
// const char *pagefile_image_name = "PAGEFILESYS";


// global
// The virtual address of the kernel pml4 table.
unsigned long gKernelPML4Address=0;

// ==================================================
// This is not global variable.
// We will use this only on this initialization here.
// This is architecture dependent.
// This variables are only for x86_64.

// small system
static unsigned long SMALL_origin_pa=0;
static unsigned long SMALL_kernel_base_pa=0;
static unsigned long SMALL_user_pa=0;
static unsigned long SMALL_cga_pa=0;
static unsigned long SMALL_frontbuffer_pa=0; 
static unsigned long SMALL_backbuffer_pa=0;
static unsigned long SMALL_pagedpool_pa=0;
static unsigned long SMALL_heappool_pa=0;
static unsigned long SMALL_extraheap1_pa=0;
static unsigned long SMALL_extraheap2_pa=0;
static unsigned long SMALL_extraheap3_pa=0;
// medium system
static unsigned long MEDIUM_origin_pa=0;
static unsigned long MEDIUM_kernel_base_pa=0;
static unsigned long MEDIUM_user_pa=0;
static unsigned long MEDIUM_cga_pa=0;
static unsigned long MEDIUM_frontbuffer_pa=0;
static unsigned long MEDIUM_backbuffer_pa=0;
static unsigned long MEDIUM_pagedpool_pa=0;
static unsigned long MEDIUM_heappool_pa=0;
static unsigned long MEDIUM_extraheap1_pa=0;
static unsigned long MEDIUM_extraheap2_pa=0;
static unsigned long MEDIUM_extraheap3_pa=0;
// large system
static unsigned long LARGE_origin_pa=0;
static unsigned long LARGE_kernel_base_pa=0;
static unsigned long LARGE_user_pa=0;
static unsigned long LARGE_cga_pa=0;
static unsigned long LARGE_frontbuffer_pa=0;
static unsigned long LARGE_backbuffer_pa=0;
static unsigned long LARGE_pagedpool_pa=0;
static unsigned long LARGE_heappool_pa=0;
static unsigned long LARGE_extraheap1_pa=0;
static unsigned long LARGE_extraheap2_pa=0;
static unsigned long LARGE_extraheap3_pa=0;


// ===================================================================
//
// #important: DANGER !!!
//
// early_get_table_pointer_va:
// #bugbug
// Isso eh um improviso, precisamos de outro endereço.
// >>>> 0x1000
// O sistema esta usando esse endereço como inicio de um heap
// onde pegamos paginas (frames?) de memoria para criarmos diretorios de paginas.
// Isso porque precisamos de endereços que terminem com pelo menos 
// 12 bits zerados.
// #todo: 
// Precisamos encontrar outro lugar para esse heap, 
// tendo em vista que o numero de diretorios criados sera grande 
// e o heap invadir outras areas.

struct bootstrap_table_pool_d BootstrapTablePoll;
struct permanent_table_pool_d PermanentTablePool;



struct shmm_user_heap_d
{
    int initialized;
    // Base of the pre-mapped user region
    //unsigned long user_heap_base;
    unsigned long next_address;

    // #todo
    // Track the limit
};
static struct shmm_user_heap_d  shmm_user_heap;



// ==================================================

//
// private functions:
//

static void __initialize_canonical_physical_regions(void);

static void __initialize_canonical_kernel_pagetables(void);

static void __initialize_ring0area(void);
static void __initialize_ring3area(void);
static void __initialize_kernelimage_region(void);

// #deprecated: This is the old frontbuffer initialization
//static void __initialize_frontbuffer(void);

// New frontbuffer
static void __initialize_new_frontbuffer(void);

// #deprecated: This is the old backbuffer initialization
// static void __initialize_backbuffer(void);

// New backbuffer
static void __initialize_new_backbuffer_in_512mb_mark(void);

static void __initialize_pagedpool(void);

static void __initialize_heappool(void);
static void __initialize_extraheap1(void);
static void __initialize_extraheap2(void);
static void __initialize_extraheap3(void);

static void __mmSetupMemoryUsage(void);


//
// Table pools
//

static void __initialize_early_table_pool(void);
static void __initialize_permanent_table_pool(void);

// ==================================================


static void __initialize_early_table_pool(void)
{
// Table pool used during the bootstrap.
// We will get tables from this reagion.

    // Base
    BootstrapTablePoll.next_table_va = 
        ____DANGER_TABLE_POINTER_HEAP_BASE;

    // Limit
    // #ps: 
    // As the first mb is 1:1 identity mapped by the bootloder
    // we can find this address at x64gpa.h (for physical addresses)
    BootstrapTablePoll.limit_va = 
        ____DANGER_TRAMPOLINE_CODE_BASE;

    BootstrapTablePoll.initialized = TRUE;
}

// #test
static void __initialize_permanent_table_pool(void)
{
    int i;

    // Map the physical frames that will back the pool
    // (identity or any free physical range you prefer)
    //unsigned long pa = 0x32000000;   // choose a free physical region
    //unsigned long va = 0x32000000;
    unsigned long pa = PERMANENT_TABLE_POOL_PA;
    unsigned long va = PERMANENT_TABLE_POOL_VA;

    // 8 × 2 MB = 16 MB
    for (i=0; i < 8; i++) 
    {   
        mm_map_2mb_region_in_pd0_imp(
            pa + (i * 0x200000),
            va + (i * 0x200000),
            0x1B    // kernel R/W, present, cache-disable optional 
        );
    }

    PermanentTablePool.base_va     = va;
    PermanentTablePool.next_table_va = va;
    PermanentTablePool.limit_va    = va + (16 * 1024 * 1024);
    PermanentTablePool.base_pa     = pa;
    PermanentTablePool.initialized = TRUE;
}


void shmm_user_heap_initialize(unsigned long base_address)
{
    shmm_user_heap.initialized = FALSE;
    shmm_user_heap.next_address = (unsigned long) base_address;
    // ...
    shmm_user_heap.initialized = TRUE;
}

// Worker: return the next 2MB slot
// See: service 55 in sc80 in sci.c
void *get_2mb_user_heap_page(void)
{
    if (shmm_user_heap.initialized != TRUE)
        return NULL;

    // #todo
    // Track the limit

    unsigned long va = shmm_user_heap.next_address;

    // Advance cursor by 2MB for next call
    shmm_user_heap.next_address += 0x200000;


// #bugbug
// We can't invade the area reserved for the pagetables.

    if (va >= PERMANENT_TABLE_POOL_VA)
    {
        panic("get_2mb_user_heap_page: Invalid address\n");
    }

    // Return pointer into already mapped region
    return (void *) va;
}



void pages_print_info(int system_type)
{

    if (system_type<0)
        return;

    switch (system_type){

    case stSmallSystem:
        printk("pages.c: Small system\n");
            /*
            printk("Origin PA:            %xH \n", SMALL_origin_pa );
            printk("Base kernel start PA: %xH \n", SMALL_kernel_base_pa );
            printk("User area start PA:   %xH \n", SMALL_user_pa );
            printk("cga memory PA:        %xH \n", SMALL_cga_pa );
            printk("frontbuffer PA:       %xH \n", SMALL_frontbuffer_pa );
            printk("backbuffer PA:        %xH \n", SMALL_backbuffer_pa );
            printk("paged memory pool PA: %xH \n", SMALL_pagedpool_pa );
            printk("heap pool PA:         %xH \n", SMALL_heappool_pa );
            printk("extraheap1 PA:        %xH \n", SMALL_extraheap1_pa );
            printk("extraheap2 PA:        %xH \n", SMALL_extraheap2_pa );
            printk("extraheap3 PA:        %xH \n", SMALL_extraheap3_pa );
            */
        break;
    case stMediumSystem:
        printk("pages.c: Medium system\n");
            /*
            printk("Origin PA:            %xH \n", MEDIUM_origin_pa );
            printk("Base kernel start PA: %xH \n", MEDIUM_kernel_base_pa );
            printk("User area start PA:   %xH \n", MEDIUM_user_pa );
            printk("cga memory PA:        %xH \n", MEDIUM_cga_pa );
            printk("frontbuffer PA:       %xH \n", MEDIUM_frontbuffer_pa );
            printk("backbuffer PA:        %xH \n", MEDIUM_backbuffer_pa );
            printk("paged memory pool PA: %xH \n", MEDIUM_pagedpool_pa );
            printk("heap pool PA:         %xH \n", MEDIUM_heappool_pa );
            printk("extraheap1 PA:        %xH \n", MEDIUM_extraheap1_pa );
            printk("extraheap2 PA:        %xH \n", MEDIUM_extraheap2_pa );
            printk("extraheap3 PA:        %xH \n", MEDIUM_extraheap3_pa );
            */
        break;
    case stLargeSystem:
        printk("pages.c: Large system\n");
            /*
            printk("Origin PA:            %xH \n", LARGE_origin_pa );
            printk("Base kernel start PA: %xH \n", LARGE_kernel_base_pa );
            printk("User area start PA:   %xH \n", LARGE_user_pa );
            printk("cga memory PA:        %xH \n", LARGE_cga_pa );
            printk("frontbuffer PA:       %xH \n", LARGE_frontbuffer_pa );
            printk("backbuffer PA:        %xH \n", LARGE_backbuffer_pa );
            printk("paged memory pool PA: %xH \n", LARGE_pagedpool_pa );
            printk("heap pool PA:         %xH \n", LARGE_heappool_pa );
            printk("extraheap1 PA:        %xH \n", LARGE_extraheap1_pa );
            printk("extraheap2 PA:        %xH \n", LARGE_extraheap2_pa );
            printk("extraheap3 PA:        %xH \n", LARGE_extraheap3_pa );
            */
        break;
    default:
        printk("pages.c: system_type failed\n");
        break;
    };

// Print given the saved addresses used in this system.
    printk("Origin PA:            %xH \n", paList[MM_COMPONENT_SYSTEM_ORIGIN_PA] );
    printk("Base kernel start PA: %xH \n", paList[MM_COMPONENT_KERNEL_BASE_PA] );
    printk("User area start PA:   %xH \n", paList[MM_COMPONENT_USER_BASE_PA] );
    printk("frontbuffer PA:       %xH \n", paList[MM_COMPONENT_FRONTBUFFER_PA] );
    printk("backbuffer PA:        %xH \n", paList[MM_COMPONENT_BACKBUFFER_PA] );
    printk("heap pool PA:         %xH \n", paList[MM_COMPONENT_HEAPPOOL_PA] );
    printk("extraheap1 PA:        %xH \n", paList[MM_COMPONENT_EXTRAHEAP1_PA] );
    printk("extraheap2 PA:        %xH \n", paList[MM_COMPONENT_EXTRAHEAP2_PA] );
    printk("extraheap3 PA:        %xH \n", paList[MM_COMPONENT_EXTRAHEAP3_PA] );
    // #todo: We have 4 paged pool areas.
    printk("paged memory pool PA: %xH \n", paList[MM_COMPONENT_PAGEDPOOL_PA] );
}



// Vamos criar uma pagetable com 512 entradas
// para mapearmos uma região da memória física.
// Em seguida instalar nas tabelas passadas via argumento.
// Os endereços virtuas das tabelas passados via parâmetro
// pertencem ao pml4 do kernel e nos permite acessar essas tabelas
// para configurarmos elas.
// #todo: This is a work in progress.
// #bugbug: 
// É uma rotina muito ruim, se possível substituir por algo melhor.

void *CreateAndIntallPageTable (
    unsigned long pml4_va,   // page map level 4
    unsigned long pml4_index,
    unsigned long pdpt_va,   // page directory pointer table
    unsigned long pdpt_index,
    unsigned long pd_va,     // page directory 
    int pd_index,            // Install the pagetable into this entry of the page directory. 
    unsigned long region_pa )
{
    panic("CreateAndIntallPageTable: suspended\n");
    return NULL;

/*
    int i=0;

    // #todo
    // Vamos criar uma pagetable com 512 entradas
    // para mapearmos uma região da memória física.

    debug_print("CreateAndIntallPageTable: [TODO] NOT TESTED YET\n");


// =========================
    if ( pml4_va == 0 ){
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pml4_va\n");
        return NULL;
    }
    if ( pml4_index <0 || pml4_index >= 512 )
    {
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pml4_index\n");
        return NULL;
    }

// ============================
    if ( pdpt_va == 0 ){
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pdpt_va\n");
        return NULL;
    }
    if ( pdpt_index <0 || pdpt_index >= 512 )
    {
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pdpt_index\n");
        return NULL;
    }

// ============================
    if ( pd_va == 0 ){
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pd_va\n");
        return NULL;
    }
    if ( pd_index <0 || pd_index >= 512 )
    {
        debug_print("CreateAndIntallPageTable: [FAIL] Invalid pd_index\n");
        return NULL;
    }


// ============================

    // Não queremos mapear o início da memória física.
    if ( region_pa == 0 ){
        panic ("CreateAndIntallPageTable: [FAIL] region_pa\n");
    }


//
// Page table
//

    unsigned long ptVA = (unsigned long) early_get_table_pointer_va();  //ok
    if ( ptVA == 0 ){
        panic ("CreateAndIntallPageTable: [FAIL] ptVA\n");
    }

    // Vamos mapear uma região de memória 
    // preenchendo a nossa page table recem criada.

    // Essa rotina preenche uma pagetable, mapeando
    // a região indicada.

    mm_fill_page_table( 
        (unsigned long) pd_va,      // directory va. 
        (int) pd_index,             // directory entry.
        (unsigned long) ptVA,       // page table va.
        (unsigned long) region_pa,  // Region 2mb pa.
        (unsigned long) 7 );        // flags.


//
// Install
//

// Vamos instalar a pagetable no diretorio de páginas.
// Antes vamos pegar o endereço físico da page table.
// Pois precisamos desse endereço pra colocar no diretório de páginas.

    // Nessa conversão precisamos usar o pml4 do kernel.
//
// Installing
//


    unsigned long *PageTable                 = (unsigned long *) ptVA;
    unsigned long *PageDirectory             = (unsigned long *) pd_va;
    unsigned long *PageDirectoryPointerTable = (unsigned long *) pdpt_va;
    unsigned long *PML4                      = (unsigned long *) pml4_va;

//
// #debug
//
    //printk("\n");
    //printk (" pt va   : %x\n",PageTable);
    //printk (" pd va   : %x\n",PageDirectory);
    //printk (" pdpt va : %x\n",PageDirectoryPointerTable);
    //printk (" pml4 va : %x\n",PML4);
    //while(1){}

    unsigned long __ptPA = (unsigned long) virtual_to_physical ( 
                                             PageTable, 
                                             gKernelPML4Address ); 


    unsigned long __pdPA = (unsigned long) virtual_to_physical ( 
                                             PageDirectory, 
                                             gKernelPML4Address ); 
                                             

    unsigned long __pdptPA = (unsigned long) virtual_to_physical ( 
                                             PageDirectoryPointerTable, 
                                             gKernelPML4Address ); 

 

//
// #debug
//
    //printk("\n");
    //printk (" pt pa   : %x\n",__ptPA);
    //printk (" pd pa   : %x\n",__pdPA);
    //printk (" pdpt pa : %x\n",__pdptPA);
    //while(1){}
 
    if ( __ptPA == 0 ){
        panic ("CreateAndIntallPageTable: __ptPA\n");
    }

    if ( __pdPA == 0 ){
        panic ("CreateAndIntallPageTable: __pdPA\n");
    }

    if ( __pdptPA == 0 ){
        panic ("CreateAndIntallPageTable: __pdptPA\n");
    }

    //============================
    // Page Directory
    // Instalando o ponteiro para a pagetable entrada do diretório.
    PageDirectory[pd_index] = (unsigned long) __ptPA;
    PageDirectory[pd_index] = (unsigned long) PageDirectory[pd_index] | 7; 


    //============================
    // Page Directory Pointer Table
    PageDirectoryPointerTable[pdpt_index] = (unsigned long) __pdPA;
    PageDirectoryPointerTable[pdpt_index] = (unsigned long) PageDirectoryPointerTable[pdpt_index] | 7; 


    //============================
    // PML4
    PML4[pml4_index] = (unsigned long) __pdptPA;
    PML4[pml4_index] = (unsigned long) PML4[pml4_index] | 7; 

    
    // Retornando o endereço virtual da pt criada.
    return (void*) ptVA;

    //panic ("CreateAndIntallPageTable: [TODO] This is a work in progress.\n");
    // #todo retorno.
    //return NULL;
    
    */
}

// #todo
// Describe this thing.
unsigned long get_new_frame(void)
{
    int i=0;

    panic("get_new_frame: [FIXME] This is a work in progress\n");

/*
    if (FT.initialized != TRUE){
        panic("get_new_frame: FT.initialized\n");
    }

// Limits
    if (FT.start_va == 0 || FT.end_va == 0 ){
        panic("get_new_frame: limits\n");
    }
*/

//fail;
    return 0;
}

// Wrapper
unsigned long alloc_frame(void)
{
    panic("alloc_frame: [FIXME] This is a work in progress\n");
    return (unsigned long) get_new_frame();
}


// ======================================================

// Isso serve pra pegarmos um endereço físico
// que servira de base para criarmos uma pagetable.
// Mas endereço físico e virtual são iguais nessa região.
// Identidade 1:1.

/*
 #bugbug
 # very important
 The function early_get_table_pointer_va() uses the address 0x1000 as base address 
 for a set of tables. These tables are been overlayed by the AP's trampoline code or/and 
 exceeding its limits.

 See:
 + early_get_table_pointer_va() in paging.c 
 + ____DANGER_TABLE_POINTER_HEAP_BASE in x64gpa.h 

*/

// #bugbug:
// Very dangerous hack

// #ps:
// We are using this one only for the tables we need
// at the early stages of kernel initialization.
// #todo: We need to create another function to get 
// the tables the ring 3 process are gonna need.

// #ps:
// The current early_get_table_pointer_va() is deliberately 
// restricted to a small, early bootstrap pool 
// (the region between ____DANGER_TABLE_POINTER_HEAP_BASE and 
// the trampoline / 0x20000). That is intentional for the tables 
// created during the very first mapping of the canonical 1 GB region.
// #todo: 
// We need a second allocator for all later page tables 
// (process page tables, extra mappings, compositor canvases, etc.).

// Early pool (BootstrapTablePoll + early_get_table_pointer_va())
// Used only while building the canonical 1 GB kernel mappings.
// Still lives in the dangerous low region (____DANGER_TABLE_POINTER_HEAP_BASE → trampoline).
// Correctly kept isolated.

unsigned long early_get_table_pointer_va(void)
{
    debug_print ("early_get_table_pointer_va:    <<<< ==== EARLY ====\n");

// 
// Increment 4KB
//

    BootstrapTablePoll.next_table_va = 
        (unsigned long) (BootstrapTablePoll.next_table_va + 0x1000);

// #todo
// Precisamos de uma nova origem.
// Os primeiros 12bits precisam ser '0'.
// VM_BASE = 0x000B8000.
// #bugbug
// Todo o espaço entre 0x1000 e 0x000B8000 esta livre ?
// Onde estao a fat e o root dir?
// MBR_ADDRESS = 0x20000. /
// Esse o o endereço mais baixo entre os endereços usados
// pelo sistema de arquivos.


// Reach the max limit.
// 0x20000 (where the trampoline is)

    if (BootstrapTablePoll.next_table_va >= BootstrapTablePoll.limit_va )
    {
        debug_print ("early_get_table_pointer_va: Limits\n");
        x_panic ("early_get_table_pointer_va: Limits");
    }

    return (unsigned long) BootstrapTablePoll.next_table_va;
}

// Permanent pool (PermanentTablePool + get_table_pointer_va())
// Initialized at the very end of __initialize_canonical_kernel_pagetables().
// 16 MB (8 × 2 MB) identity-mapped with flags 0x1B.
// All cloning paths (CloneKernelPML4, CloneKernelPDPT0, CloneKernelPD0, clone_pml4) 
// now correctly use the permanent worker.

// from permanent area
unsigned long get_table_pointer_va(void)
{

    debug_print ("get_table_pointer_va:    <<<< ==== PERMANENT ====\n");

    if (PermanentTablePool.initialized != TRUE) {
        x_panic("get_table_pointer_va: pool not initialized");
    }

    // Advance by 4 KB
    PermanentTablePool.next_table_va += 0x1000;

    if (PermanentTablePool.next_table_va >= PermanentTablePool.limit_va) {
        x_panic("get_table_pointer_va: pool exhausted");
    }

    // Tables must be 4 KB aligned (they already are)
    return PermanentTablePool.next_table_va;
}


// CloneKernelPD0:
// Clone the kernel's pd0. (Page Directory 0).
// OUT: The virtual address for the new directory.

void *CloneKernelPD0(void)
{
    register int i=0;
    unsigned long destAddressVA=0; 

// Pegamos um edereço que serve de base para
// criarmos um pd.
// Identidade 1:1.

    //destAddressVA = (unsigned long) early_get_table_pointer_va();
    destAddressVA = (unsigned long) get_table_pointer_va();
    if ( destAddressVA == 0 ){
        panic ("CloneKernelPD0: destAddressVA\n");
    }

// The virtual address of the kernel page directory and
// the virtual address of the new page directory.
// #bugbug: What directory we are using right now? kernel?

    unsigned long *src = (unsigned long *) kernel_mm_data.pd0_va; //gKernelPML4Address;
    unsigned long *dst = (unsigned long *) destAddressVA;  

// Copy
    for ( i=0; i < 512; ++i ){
        dst[i] = (unsigned long) src[i];
    };

// The virtual address of the new pml4
    return (void *) destAddressVA;
}

// CloneKernelPDPT0:
// Clone the kernel's pdpt0. (Page Directory Pointer Table 0).
// OUT: The virtual address for the new pdpt.
void *CloneKernelPDPT0(void)
{
    register int i=0;
    unsigned long destAddressVA=0; 

// Pegamos um edereço que serve de base para
// criarmos um pdpt.
// Identidade 1:1.

    //destAddressVA = (unsigned long) early_get_table_pointer_va(); 
    destAddressVA = (unsigned long) get_table_pointer_va(); 
    if ( destAddressVA == 0 ){
        panic ("CloneKernelPDPT0: destAddressVA\n");
    }

// The virtual address of the kernel page directory and
// the virtual address of the new page directory.
// #bugbug: What directory we are using right now? kernel?

    unsigned long *src = (unsigned long *) kernel_mm_data.pdpt0_va;
    unsigned long *dst = (unsigned long *) destAddressVA;

// Copy
    for ( i=0; i < 512; ++i ){
        dst[i] = (unsigned long) src[i];
    };

// Done.
// The virtual address of the new pml4. 
    return (void *) destAddressVA;
}

// CloneKernelPML4:
// Clone the kernel pml4.
// OUT: The virtual address for the new pml4.
void *CloneKernelPML4(void)
{
    register int i=0;
    unsigned long destAddressVA=0; 

// Pegamos um edereço físico que serve de base para
// criarmos um pml4.
// Mas endereço físico e virtual são iguais nessa região.
// Identidade 1:1.

    //destAddressVA = (unsigned long) early_get_table_pointer_va(); 
    destAddressVA = (unsigned long) get_table_pointer_va(); 
    if (destAddressVA == 0){
        panic ("CloneKernelPML4: destAddressVA\n");
    }

// The virtual address of the kernel page directory and
// the virtual address of the new page directory.
// #bugbug: 
// What directory we are using right now? kernel?

    unsigned long *src = (unsigned long *) gKernelPML4Address;
    unsigned long *dst = (unsigned long *) destAddressVA;  

// Copy
    for ( i=0; i < 512; ++i ){
        dst[i] = (unsigned long) src[i];
    };

// Done.
// The virtual address of the new pml4. 
    return (void *) destAddressVA;
}

// clone_pml4:
// Clone a given page directory.
// We want to clone the current directory,
// so the child process has the same directory as the parent process.
// Is this a valid address?
// It belongs to the directory we are using right now?
// OUT: The address of the new pml4.
void *clone_pml4(unsigned long pml4_va)
{
    register int i=0;
    unsigned long destAddressVA=0; 

// #test
// no directory in the address '0'

    if (pml4_va == 0){
        panic("clone_pml4: pml4_va\n");
    }

// Get a target address for the directory.
// #bugbug:
// We are using that routine to get a poiter for a table.
// Is that a virtual address ?
// What about the size?
// Pegamos um edereço que serve de base para
// criarmos um pml4.
// Identidade 1:1.

    //destAddressVA = (unsigned long) early_get_table_pointer_va();
    destAddressVA = (unsigned long) get_table_pointer_va();
    if (destAddressVA == 0){
        panic ("clone_pml4: destAddressVA\n");
    }

// Initialization
    unsigned long *src = (unsigned long *) pml4_va;
    unsigned long *dst = (unsigned long *) destAddressVA;

// Copy
    for ( i=0; i < 512; ++i ){
        dst[i] = (unsigned long) src[i]; 
    };

// The address of the new pml4.
    return (void *) destAddressVA;
}


/*
// #test
// Worker
int __findhole_in_pml4(unsigned long pml4_va);
int __findhole_in_pml4(unsigned long pml4_va)
{
// IN: The va for the pml4.
// OUT: Return the index for the empty spot.

    register int i=0;
    int Max=512; //#todo: Use definition.
    unsigned long *base = (unsigned long *) pml4_va;


// #bugbug
// #todo
// Check valid va for pml4.
// There is a lot if invalid address to put a pml4.
// #todo: Actually we need to put them all into a 
// single big place. It's gonna be easier to track
// the validation.

    if (pml4_va == RING0AREA_VA)
        goto fail;
    if (pml4_va == RING3AREA_VA)
        goto fail;
    if (pml4_va == KERNELIMAGE_VA)
        goto fail;
    // ...   

    for (i=0; i<Max; i++)
    {
        if (base[i] == 0)
        {
            // Return the index for the empty spot.
            return (int) i;
        }    
    };
fail:
    return (int) -1;
}
*/


// #Importante
// Agora vamos calcular a quantidade de memória física usada 
// até agora.
// Levando em conta a inicialização que fizemos nessa rotina.
// Estamos deixando de fora a memória dos dispositivos, pois a 
// memória usada pelos dispositivos possuem endereço físico, 
// mas está na parte alta do endereçamento físico, 
// muito além da memória RAM instalada.
// Com a exceção da vga, que fica antes de 1MB.
// Os dispositivos por enquanto são memória de vídeo e 
// placa de rede.
// Tem a questão do dma a se considerar também.
// Tem dma abaixo da marca de 16mb.
// Tem dma que usa memória virtual.
// Used.
// #todo: mm_used_lfb ??

static void __mmSetupMemoryUsage(void)
{
// Local worker.
// Called by pagesInitializePaging().

    //debug_print("__mmSetupMemoryUsage: Setup memory usage\n");

// used memory:
    MemorySizeInfo.Used = 
        (unsigned long) ( 
        mm_used_ring0_area +  
        mm_used_ring3_area +  
        mm_used_kernelimage +
        mm_used_backbuffer + 
        mm_used_pagedpool + 
        mm_used_heappool + 
        mm_used_extraheap1 + 
        mm_used_extraheap2 + 
        mm_used_extraheap3 +
        mm_used_frame_table + 
        mm_used_module0 
    );

// free memory
    MemorySizeInfo.Free = 
        (unsigned long) (MemorySizeInfo.Total - MemorySizeInfo.Used);

// MemorySizeInfo.Free  is the size in KB.
// MemorySizeInfo.Total is the size in KB.
// MemorySizeInfo.Used  is the size in KB.
// #todo:
// We need to change these names including KB at the end of them.
// ex: memorysizeTotal_KB

}

// Is it a valid structure?
int isValidPageStruct(struct page_d *p)
{
    if ((void*) p == NULL)
        return FALSE;

    if (p->used == TRUE && p->magic == 1234)
        return TRUE;

    return FALSE;
}

// Mark the page as free
void freePage(struct page_d *p)
{
    if ((void*) p == NULL)
    {
        // #debug ?
        return;  
    }

    // Free it!
    if ( p->used == TRUE && p->magic == 1234 )
    {
        p->free = TRUE;
    }
}

// Mark the page as not free
void notfreePage(struct page_d *p)
{
    if ((void*) p == NULL)
    {
        // #debug ?
        return; 
    }
 
    // Not free!
    if ( p->used == 1 && p->magic == 1234 ){ p->free = 0; }
}

// Esta alinhado à página.
// #todo: Explain it better.
int mm_is_page_aligned_va(unsigned long va)
{
    if ( (va & 0xFFF) == 0 ){
        return TRUE;
    }
    return FALSE;
}

// #todo
void pages_calc_mem(void)
{
    int a=0;
    int b=0;
    int i=0;
    int j=0;
    int k=0;
    int free=0;

    unsigned long *pml4 = (unsigned long *) gKernelPML4Address;  //pa
    unsigned long *pdpt;
    unsigned long *pg_dir;
    unsigned long *pg_tbl;

    printk ("\n\n");

    //for(i=0 ; i<PAGING_PAGES ; i++)
    //    if (!mem_map[i]) free++;
    //printk("%d pages free (of %d)\n\r",free,PAGING_PAGES);


    for (a=0; a<512; a++)
    {
        if ( pml4[a] & 1 )
        {
            pdpt = (unsigned long *) (0xFFFFFFFFF000 & pml4[a]);
            for (b=0; b<512; b++)
            {
                if ( pdpt[b] & 1 )
                {
                    pg_dir = (unsigned long *) (0xFFFFFFFFF000 & pdpt[b]);
                    for (i=0; i<512; i++)
                    {
                        if ( pg_dir[i] & 1 )    //if (1 & pg_dir[i])
                        {
                            pg_tbl = (unsigned long *) (0xFFFFFFFFF000 & pg_dir[i]);

                            // ugly
                            for ( j=k=0; j<512; j++ )
                            {
                                if (pg_tbl[j] & 1){ k++; }
                            };
                            printk ("%d|%d:  dir[%d]  uses  %d  pages\n",a,b,i,k);
                        }
                    };
                }
            };
        }
    };

    // refresh_screen();
}

/*
// 8 pagetables
// #bugbug: IT IS NOT WORKING!
// #todo: THIS IS A WORK IN PROGRESS
void *mm_allocate_memory_for_new_paged_pool(void);
void *mm_allocate_memory_for_new_paged_pool(void)
{
    //#test: mapeando varias pagetables.
    //cada pagetable aloca 2mb.

    // 16 mb começando em 200mb mark.
    unsigned long region_start_pa = (200*1024*1024);

    void *first_va_allocated_for_pts;
    
// alocando memoria virtual
// onde colocaremos 8 pagetables.

    first_va_allocated_for_pts = (void *) allocPages(8);
    if ((void*) first_va_allocated_for_pts == NULL )
    {
        //fail
        return NULL;
    }
    
    //IN:
    mm_fill_n_pagetables(
        KERNEL_PD_PA, // va do pd do kernel
        400,          // directory first entry of a sequence
        8,            // number of entries in the dir.
        first_va_allocated_for_pts, // first pt va of a sequence.
        region_start_pa,     // region start pa of a sequence
        8*(2*1024*1024),  // quantos megas na area alocada.
        7 );              // flags para user code. 

    //#todo: retornar o endereço referente
    //à primeira entrada.
    // (400 * (2*1024*1024)
    // 2mb por entrada.
    
    // o endereço virtual onde começa a área alocada.
    // no espaço de endereçamento do kernel.
    unsigned long base_va = (400 * (2*1024*1024));

    //flush the current pml4..
    //#bugbg: mas precisa ser o do kernel
    //entao precisamos chamar essa rotina na inicializaçao do kernel.
    asm ("movq %cr3, %rax");
    asm ("movq %rax, %cr3");
    
    return (void*) base_va;
}
*/



/*
//
// IN:
//
// directory_va: 
//     Endereço virtual do diretório de páginas
//     onde serão colocadas 'n' entradas que apontam 
//     para n pagetables. 
//
// directory_first_entry: 
//     Índice da primeira entrada no diretorio indicado,
//     Essa é a primeira de uma sequencia de n entradas.
//
// number_of_entries:
//     Numero de entadas que iremos criar,começando
//     da primeira indicada logo acima.
//
// first_pt_va:
//     Endereço virtual da primeira tabela de páginas.
//     Lembrando que as outras pagetables devem
//     ser subsequentes a essa. Cada uma tem 4kb.
//
// region_start_pa: 
//     Endereço físico do inicio da região que queremos
// mapear. O tamanho dessa região deve estar de acordo
// com a quantidade de tabelas que queremos criar.
// cada tabela consegue mapear 2mb.
//
// region_size_in_mb:
//     tamanho da regiao dado em mb.
//     usado pra conferir se os dados acima estao consistentes
//     ajudar na contabilidade.
//
// flags:
//     As flags usadas em todas as entradas da pagetable
//     e na entrada do diretório de páginas.

// #todo: THIS IS A WORK IN PROGRESS
int 
mm_fill_n_pagetables( 
    unsigned long directory_va, 
    int           directory_first_entry,
    int           number_of_entries,
    unsigned long first_pt_va,
    unsigned long region_start_pa,
    int           region_size_in_mb,
    unsigned long flags );

int 
mm_fill_n_pagetables( 
    unsigned long directory_va, 
    int           directory_first_entry,
    int           number_of_entries,
    unsigned long first_pt_va,
    unsigned long region_start_pa,
    int           region_size_in_mb,
    unsigned long flags )
{

// o pd do kernel tem endreços fisico e virtual iguais.
    //unsigned long pd_pa = directory_va;
    unsigned long pd_pa = KERNEL_PD_PA;
    
// entries iterator
    int e  =directory_first_entry;
    int max=number_of_entries;


// #bugbug: Talvez esses endereços não sejam válidos 
// para fazermos isso.
// #temos que criar um array de endereços de pagetables
// e esses endereços serão usados pra essa alocação.
    unsigned long pt_va = first_pt_va;
    unsigned long address = region_start_pa;


    for( e = directory_first_entry;
         e < number_of_entries;
         e++ )
    {
        mm_fill_page_table( 
            (unsigned long) pd_pa,         // pd 
            (int) e,            // entry
            (unsigned long) pt_va,    // pt
            (unsigned long) address,  // region base 
            (unsigned long) flags );  // flags
        
        // proximos 2mb.
        address = address + (2*1024*1024);
        pt_va   = pt_va   + (4*1024);  //
    }
    
    return 0;
}
*/


// local worker
// Inicializando as variáveis de contagem de uso de memória ram.
// Talvez ja tenhamos feito isso antes, mas não tem problema.
void __initialize_ram_usage_varables(void)
{
// Called by pagesInitializePaging().

// The whole range
    MemorySizeInfo.Used = 0;
    MemorySizeInfo.Free = 0;

// Components.
    mm_used_ring0_area = 0;
    mm_used_ring3_area = 0; 
    mm_used_kernelimage = 0;
    mm_used_backbuffer = 0; 
    mm_used_pagedpool = 0; 
    mm_used_heappool = 0;
    mm_used_extraheap1 = 0;
    mm_used_extraheap2 = 0; 
    mm_used_extraheap3 = 0; 
    mm_used_frame_table = 0;

    mm_used_module0 = 0;  // Loadable module
}

static void __initialize_canonical_physical_regions(void)
{
// Called by pagesInitializePaging().

// small systems
    SMALL_origin_pa      = (unsigned long) SMALLSYSTEM_ORIGIN_ADDRESS;
    SMALL_kernel_base_pa = (unsigned long) SMALLSYSTEM_KERNELBASE;
    SMALL_user_pa        = (unsigned long) SMALLSYSTEM_USERBASE;
    SMALL_cga_pa         = (unsigned long) SMALLSYSTEM_CGA;
    SMALL_frontbuffer_pa = (unsigned long) gSavedLFB;      //frontbuffer // #todo: precisamos que o bl passe  endereço físico para mapearmos o lfb.
    SMALL_backbuffer_pa  = (unsigned long) NEW_BACKBUFFER_VA;  // backbuffer
    SMALL_pagedpool_pa   = (unsigned long) SMALLSYSTEM_PAGEDPOLL_START;  // PAGED POOL
    SMALL_heappool_pa    = (unsigned long) SMALLSYSTEM_HEAPPOLL_START;
    SMALL_extraheap1_pa  = (unsigned long) SMALLSYSTEM_EXTRAHEAP1_START;
    SMALL_extraheap2_pa  = (unsigned long) SMALLSYSTEM_EXTRAHEAP2_START;
    SMALL_extraheap3_pa  = (unsigned long) SMALLSYSTEM_EXTRAHEAP3_START;

// medium systems
    MEDIUM_origin_pa      = (unsigned long) MEDIUMSYSTEM_ORIGIN_ADDRESS;
    MEDIUM_kernel_base_pa = (unsigned long) MEDIUMSYSTEM_KERNELBASE;
    MEDIUM_user_pa        = (unsigned long) MEDIUMSYSTEM_USERBASE;
    MEDIUM_cga_pa         = (unsigned long) MEDIUMSYSTEM_CGA;
    MEDIUM_frontbuffer_pa = (unsigned long) gSavedLFB; // #todo: precisamos que o bl passe  endereço físico para mapearmos o lfb.
    MEDIUM_backbuffer_pa  = (unsigned long) NEW_BACKBUFFER_VA;  // backbuffer
    MEDIUM_pagedpool_pa   = (unsigned long) MEDIUMSYSTEM_PAGEDPOLL_START;
    MEDIUM_heappool_pa    = (unsigned long) MEDIUMSYSTEM_HEAPPOLL_START;
    MEDIUM_extraheap1_pa  = (unsigned long) MEDIUMSYSTEM_EXTRAHEAP1_START;
    MEDIUM_extraheap2_pa  = (unsigned long) MEDIUMSYSTEM_EXTRAHEAP2_START;
    MEDIUM_extraheap3_pa  = (unsigned long) MEDIUMSYSTEM_EXTRAHEAP3_START;

// large systems
    LARGE_origin_pa      = (unsigned long) LARGESYSTEM_ORIGIN_ADDRESS;
    LARGE_kernel_base_pa = (unsigned long) LARGESYSTEM_KERNELBASE;
    LARGE_user_pa        = (unsigned long) LARGESYSTEM_USERBASE;
    LARGE_cga_pa         = (unsigned long) LARGESYSTEM_CGA;
    LARGE_frontbuffer_pa = (unsigned long) gSavedLFB; // #todo: precisamos que o bl passe  endereço físico para mapearmos o lfb.
    LARGE_backbuffer_pa  = (unsigned long) NEW_BACKBUFFER_VA;  // backbuffer
    LARGE_pagedpool_pa   = (unsigned long) LARGESYSTEM_PAGEDPOLL_START;
    LARGE_heappool_pa    = (unsigned long) LARGESYSTEM_HEAPPOLL_START;
    LARGE_extraheap1_pa  = (unsigned long) LARGESYSTEM_EXTRAHEAP1_START;
    LARGE_extraheap2_pa  = (unsigned long) LARGESYSTEM_EXTRAHEAP2_START;
    LARGE_extraheap3_pa  = (unsigned long) LARGESYSTEM_EXTRAHEAP3_START;
}

// ----------------------

// local worker
// Primeiros 2MB.  0 ~ 0x1FFFFF
// 0virt
// RING0AREA_VA
//   0 = Primeiros 2MB da memória RAM.
// mm_used_ring0_area = (1024 * 1);  //1mb, pois seremos sobrepostos pela imagem do kernel.  
// mm_used_ring0_area = (1024 * 2);  
// kernel_address_pa = 0h;
// (0fis = 0virt)
// Essa é a área do kernel. Começa no início da memória RAM
// e possui 2MB de tamanho.
// #importante
// Essa primeira entrada esta funcionando.
// Conseguimos usar essa identidade 1:1,
// tanto aqui no bl, quanto no kernel.
// #todo: Essa variável salva a quantidade de memória
// usada por essa área.
// (2 MB).
// Criamos a pagetable.
// Criando a primeira entrada do diretório.
// Isso mapeia os primeiros 2MB da memória RAM em ring0.
// SMALL_origin_pa = kernel_address_pa;

// User-side
static void __initialize_ring0area(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_ring0area = 
        (unsigned long *) early_get_table_pointer_va();  //PAGETABLE_RING0AREA; 

// kernel_address_pa: 
// Início da memória RAM.

// pa
    paList[MM_COMPONENT_SYSTEM_ORIGIN_PA] = (unsigned long) SYSTEM_ORIGIN;
    unsigned long kerneladdress_pa = (unsigned long) SYSTEM_ORIGIN;

// va
    vaList[MM_COMPONENT_SYSTEM_ORIGIN_VA] = (unsigned long) RING0AREA_VA;
    g_ring0area_va = (unsigned long) RING0AREA_VA;

// pdindex
    int pdindex = (int) X64_GET_PDE_INDEX(RING0AREA_VA);
// size
// 1MB, pois seremos sobrepostos pela imagem do kernel.  
    mm_used_ring0_area = (1024 * 1);  

    // kernel_address_pa = 0h;
    // (0fis = 0virt)
    // Essa é a área do kernel. Começa no início da memória RAM
    // e possui 2MB de tamanho.

// #importante
// Essa primeira entrada esta funcionando.
// Conseguimos usar essa identidade 1:1,
// tanto aqui no bl, quanto no kernel.
// #todo: Essa variável salva a quantidade de memória
// usada por essa área.
// (2 MB).
// Criamos a pagetable.
// Criando a primeira entrada do diretório.
// Isso mapeia os primeiros 2MB da memória RAM em ring0.
// SMALL_origin_pa = kernel_address_pa;

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,       // pd 
        (int) pdindex,                      // entry
        (unsigned long) &pt_ring0area[0],   // pt
        (unsigned long) kerneladdress_pa,   // region base
        (unsigned long) ( PAGE_WRITE | PAGE_PRESENT ) );  // flags=3
}


// local worker
// Uma área em user mode. 0x00200000 ~ 0x003FFFFF
// 0x00200000vir - Começa na marca de 32mb fis.
// RING3AREA_VA
//   1 = Area em user mode que começa em 32MB da memória física.
// mm_used_ring3_area = (1024 * 2);  //2mb
// user_address_pa = 0x02000000
// 32MB mark
// 0x02000000pys = 0x00200000vir  ?? 
// Essa é uma área em user mode
// (2 MB).
// Criamos a pagetable.
// Criando a entrada número 1 do diretório.
// Isso mapeia 2 MB de memória em user mode.
// SMALL_user_pa = user_address_pa
// user_address_pa = 0x02000000
// 32MB mark
// 0x02000000pys = 0x00200000vir  ?? 
// Essa é uma área em user mode
// size = (2 MB).

// User-side
static void __initialize_ring3area(void)
{
// #todo
// Pra que essa area esta sendo usada?

    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_ring3area = 
        (unsigned long *) early_get_table_pointer_va();

// pa
// user_address_pa:   
// User area, (32MB mark) 0x02000000.
    paList[MM_COMPONENT_USER_BASE_PA] = (unsigned long) USER_BASE_PA;
    unsigned long useraddress_pa = (unsigned long) USER_BASE_PA;

// va
    vaList[MM_COMPONENT_USER_BASE_VA] = (unsigned long) RING3AREA_VA;
    g_ring3area_va = (unsigned long) RING3AREA_VA;

// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(RING3AREA_VA);
// size
    mm_used_ring3_area = (1024 * 2);  //2mb

// Criamos a pagetable.
// Criando a entrada número 1 do diretório.
// Isso mapeia 2 MB de memória em user mode.
// SMALL_user_pa = user_address_pa

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,      // pd 
        (int) pdindex,                     // entry
        (unsigned long) &pt_ring3area[0],  // pt
        (unsigned long) useraddress_pa,    // region base
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7
}


// local worker
// A imagem do kernel.  0x30000000 ~ 0x301FFFFF
// 0x30000000virt
// KERNELIMAGE_VA
// 384 = Imagem do kernel que começa em 1MB da memória física.
// mm_used_kernelimage = (1024 * 2);  //2mb
// kernel_base_pa = 0x100000pys
// (0x100000pys = 0x30000000virt).
// Configurando a área de memória onde ficará a imagem do kernel.
// Isso mapeia 2MB começando do primeiro mega. 
// (kernel mode).
// Preenchendo a tabela pt_ring0area.
// 'kernel_base_pa' é o endereço físico da imagem do kernel.
// Criamos a pagetable.
// Criamos a entrada 384 apontando para a pagetable.
// SMALL_kernel_base_pa = kernel_base_pa;

// Kernel-side
static void __initialize_kernelimage_region(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_kernelimage = 
        (unsigned long *) early_get_table_pointer_va();  //PAGETABLE_KERNELIMAGE; 

// pa
// kernel_base_pa:    
// Início da imagem do kernel. (1MB mark).
    paList[MM_COMPONENT_KERNEL_BASE_PA] = (unsigned long) KERNEL_BASE_PA;
    unsigned long kernelimage_pa = (unsigned long) KERNEL_BASE_PA;

// va
    vaList[MM_COMPONENT_KERNEL_BASE_VA] = (unsigned long) KERNELIMAGE_VA;
    g_kernelimage_va = (unsigned long) KERNELIMAGE_VA;

// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(KERNELIMAGE_VA);
// size
    mm_used_kernelimage = (1024 * 2);  // 2 MB

// kernel_base_pa = 0x100000pys
// (0x100000pys = 0x30000000virt).
// Configurando a área de memória onde ficará a imagem do kernel.

// Isso mapeia 2MB começando do primeiro mega. 
// (kernel mode).
// Preenchendo a tabela pt_ring0area.
// 'kernel_base_pa' é o endereço físico da imagem do kernel.
// Criamos a pagetable.
// Criamos a entrada 384 apontando para a pagetable.
// SMALL_kernel_base_pa = kernel_base_pa;

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,        // pd 
        (int) pdindex,                       // entry
        (unsigned long) &pt_kernelimage[0],  // pt
        (unsigned long) kernelimage_pa,      // region base
        (unsigned long) ( PAGE_WRITE | PAGE_PRESENT ) );  // flags=3
}


// The frontbuffer - (LFB)
// local worker
// see: x64gva.h
// FRONTBUFFER_VA - 0x0000000030200000
// The physical address of the LFB was given by the bootloader.
// The bootloader got this address via VESA initialization
// in 16bit mode using BIOS.
// ------------------------------------
// Size?
// We don't know the size of the LFB.
// #todo: We need a routine to get this information.
// So, this way we're gonna map only 2MB of the LFB,
// given us a resolution of 800x600.
// ------------------------------------
// mm_used_lfb = (1024 * 2); 
// ------------------------------------
// In this routine:
//  + Criamos uma pagetable.
//  + Apontamos a pagetable para uma entrada do diretório do kernel.

// User-side
/*
// #deprecated: Old frontbuffer
static void __initialize_frontbuffer(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

// The pagetable for the frontbuffer.
// #warning: 
// It has 512 entries, given us 2MB, using 4KB pages.
    unsigned long *pt_frontbuffer = 
        (unsigned long *) early_get_table_pointer_va();  //PAGETABLE_FRONTBUFFER;

// -----------------------------------------
// pa
// Saving the physical address into a global variable.
    paList[MM_COMPONENT_FRONTBUFFER_PA] = (unsigned long) SMALL_frontbuffer_pa;

    // Local variable
    //unsigned long framebuffer_pa = (unsigned long) SMALL_frontbuffer_pa;

// -----------------------------------------
// va
// Saving the virtual address into a global variable.
    vaList[MM_COMPONENT_FRONTBUFFER_VA] = (unsigned long) FRONTBUFFER_VA;

// -----------------------------------------
// pd index
// Using the va.
    int pdindex = (int) X64_GET_PDE_INDEX(FRONTBUFFER_VA);

// -----------------------------------------
// size
// Provisorio.
    mm_used_lfb = (1024 * 2);

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.

    mm_fill_page_table( 
        (unsigned long) target_pd_va,        // pd 
        (int) pdindex,                       // entry
        (unsigned long) &pt_frontbuffer[0],  // pt
        (unsigned long) framebuffer_pa,      // region base
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7
}
*/

// #test:
// New frontbuffer
static void __initialize_new_frontbuffer(void)
{

    display_set_frontbuffer_pa(SMALL_frontbuffer_pa);
    display_set_frontbuffer_va(FRONTBUFFER_VA);
 
 
    // First 2MB
    mm_map_2mb_region_in_pd0_imp(
        (SMALL_frontbuffer_pa + 0), 
        (FRONTBUFFER_VA + 0), 
        0x1F 
    );
    // Second 2MB
    mm_map_2mb_region_in_pd0_imp(
        (SMALL_frontbuffer_pa + 0x200000),
        (FRONTBUFFER_VA + 0x200000),
        0x1F 
    );

    // #todo:
    // We can map more consecutive if the next are became free or 
    // if we pick another origin.

    //mm_map_2mb_region_in_pd0_imp(0x20400000,0x20400000,0x1F);
    //mm_map_2mb_region_in_pd0_imp(0x20600000,0x20600000,0x1F);
    //mm_map_2mb_region_in_pd0_imp(0x20800000,0x20800000,0x1F);
    // ...

// -----------------------------------------
// pa
// Saving the physical address into a global variable.
    paList[MM_COMPONENT_FRONTBUFFER_PA] = (unsigned long) SMALL_frontbuffer_pa;

// -----------------------------------------
// va
// Saving the virtual address into a global variable.
    vaList[MM_COMPONENT_FRONTBUFFER_VA] = (unsigned long) FRONTBUFFER_VA;

// -----------------------------------------

    // Size = (2MB *2)
    mm_used_lfb = (1024 * 2 * 2);


/*
//
// Setup the new backbuffer globals
//

    unsigned long CurrentBackbufferPA = display_get_backbuffer_pa();
    unsigned long CurrentBackbufferVA = display_get_backbuffer_va();

    paList[MM_COMPONENT_BACKBUFFER_PA] = (unsigned long) CurrentBackbufferPA;
    vaList[MM_COMPONENT_BACKBUFFER_VA] = (unsigned long) CurrentBackbufferVA;

    // size
    //mm_used_backbuffer = (1024 * 2); // 2MB
    mm_used_backbuffer = (1024 * 2 * 5); // 2MB * 5
*/
}



// The backbuffer.
// local worker
// (2MB Backbuffer)
// -------------------------
// va:
//   BACKBUFFER_VA = 0x30400000.
//   (0x30400000 ~ 0x305FFFFF? )
// -----------------------------
// mm_used_backbuffer = (1024 * 2);  
// -----------------------------
//   #warning:
//   We already reserved a big area in the physical memory
//   for the backbuffer. Maybe we're gonna have a bigger backbuffer,
//   stay tuned.
// -----------------------------
// This routine:
//  + Mapeando 2mb de memória em ring3 para o backbuffer.
//  + Criamos a pagetable.
//  + Apontamos a pagetable para uma entrada do diretório do kernel.
//

// Mapping the backbuffer.
// see: BACKBUFFER_PA in x64gpa.h
// see: BACKBUFFER_VA in x64gva.h

// User-side

/*
// #deprecated: This is the old backbuffer initialization
static void __initialize_backbuffer(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

// The pagetable for the backbuffer.
// #warning: 
// It has 512 entries, given us 2MB, using 4KB pages.
    unsigned long *pt_backbuffer = 
        (unsigned long *) early_get_table_pointer_va();

// #warning:
// SMALL_backbuffer_pa points to BACKBUFFER_PA.

// ----------------------------
// pa
// Saving the physical address into a global variable.
    paList[MM_COMPONENT_BACKBUFFER_PA] = (unsigned long) SMALL_backbuffer_pa;
    // Local variable.
    //unsigned long backbuffer_pa = (unsigned long) SMALL_backbuffer_pa; 

// ----------------------------
// va
// Saving the virtual address into a global variable.
    unsigned long CurrentBackbufferVA = (unsigned long) display_get_backbuffer_va();

    vaList[MM_COMPONENT_BACKBUFFER_VA] = (unsigned long) CurrentBackbufferVA; //BACKBUFFER_VA;

// ----------------------------
// pd index
// Based on our va.
    //int pdindex = (int) X64_GET_PDE_INDEX(BACKBUFFER_VA);
    int pdindex = (int) X64_GET_PDE_INDEX(CurrentBackbufferVA);

// size
    mm_used_backbuffer = (1024 * 2);

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
// #importante:
// Flags for user mode.
// The display server is gonna need this.

    mm_fill_page_table( 
        (unsigned long) target_pd_va,       // pd 
        (int) pdindex,                      // entry
        (unsigned long) &pt_backbuffer[0],  // pt
        (unsigned long) backbuffer_pa,      // region base
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7
}
*/

// New backbuffer at 512mb mark
static void __initialize_new_backbuffer_in_512mb_mark(void)
{

    // 512mb mark - free

    display_set_backbuffer_pa(0x20000000);  // NEW_BACKBUFFER_PA
    display_set_backbuffer_va(0x20000000);  // NEW_BACKBUFFER_VA

    mm_map_2mb_region_in_pd0_imp(0x20000000,0x20000000,0x1F);
    mm_map_2mb_region_in_pd0_imp(0x20200000,0x20200000,0x1F);
    mm_map_2mb_region_in_pd0_imp(0x20400000,0x20400000,0x1F);
    mm_map_2mb_region_in_pd0_imp(0x20600000,0x20600000,0x1F);
    mm_map_2mb_region_in_pd0_imp(0x20800000,0x20800000,0x1F);
    // ...


//
// Setup the new backbuffer globals
//

    paList[MM_COMPONENT_BACKBUFFER_PA] = (unsigned long) 0x20000000;  //CurrentBackbufferPA;
    vaList[MM_COMPONENT_BACKBUFFER_VA] = (unsigned long) 0x20000000;  // CurrentBackbufferVA;

    // size
    //mm_used_backbuffer = (1024 * 2); // 2MB
    mm_used_backbuffer = (1024 * 2 * 5); // 2MB * 5
}


// local worker
// Paged pool area. 0x30600000 ~ 0x307FFFFF
// 0x30600000
// PAGEDPOOL_VA
// 387 = Paged pool area.
// mm_used_pagedpool = (1024 * 2);  //2mb 
// 0x30600000;  // 2mb a mais que o backbuffer
// g_pagedpool_va = (unsigned long) PAGEDPOOL_VA;
// mapeando 2mb de memória em ring3 para o pagedpool.

// User-side
static void __initialize_pagedpool(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_pagedpool = 
        (unsigned long *) early_get_table_pointer_va();  //PAGETABLE_PAGEDPOOL;

// pa
    paList[MM_COMPONENT_PAGEDPOOL_PA] = (unsigned long) SMALL_pagedpool_pa;
    unsigned long pagedpool_pa = (unsigned long) SMALL_pagedpool_pa;

// va
// Esse é o endereço virtual do início do pool de pageframes.
// #bugbug: O paged pool so tem 2mb, veja pages.c
// então só podemos mapear 2*1024*1024/4096 páginas.
// 0x30600000;  // 2mb a mais que o backbuffer
    vaList[MM_COMPONENT_PAGEDPOOL_VA] = (unsigned long) PAGEDPOOL_VA;
    g_pagedpool_va = (unsigned long) PAGEDPOOL_VA;


// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(PAGEDPOOL_VA);
// size
    mm_used_pagedpool = (1024 * 2);  //2mb 

// mapeando 2mb de memória em ring3 para o pagedpool.
// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,      // pd 
        (int) pdindex,                     // entry
        (unsigned long) &pt_pagedpool[0],  // pt
        (unsigned long) pagedpool_pa,      // region base 
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7
}

// local worker
// Heaps support.
// Pool de heaps.
// Esses heaps serão usados pelos processos.
// Preparando uma área de memória grande o bastante para conter 
// o heap de todos os processos.
// ex: 
// Podemos dar 128 KB para cada processo inicialmente.
// 2048 KB = (2 MB).
// >> (user mode).
// #importante:
// Os endereços físico e virtual são iguais para essa tabela.
// #bugbug
// Lembrando que esses heaps estão em ring3.
// O Window server é um processo em ring0.
// Vamos garantir que ele não use um heap vindo desse pool.
// Pois ele tem seu próprio heap em ring0.

// User-side
static void __initialize_heappool(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

// The pagetable.
    unsigned long *pt_heappool = 
        (unsigned long *) early_get_table_pointer_va();  //PAGETABLE_HEAPPOOL; 

// pa.
    paList[MM_COMPONENT_HEAPPOOL_PA] = (unsigned long) SMALL_heappool_pa;
    unsigned long heappool_pa = (unsigned long) SMALL_heappool_pa;

// va. 0x30800000;
    vaList[MM_COMPONENT_HEAPPOOL_VA] = (unsigned long) HEAPPOOL_VA;
    g_heappool_va = (unsigned long) HEAPPOOL_VA;


// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(HEAPPOOL_VA);
// Used memory. 2048 KB.
    mm_used_heappool = (1024 * 2);

// -----------------------
// The heaps in the pool.
// see: process.h and x64gpa.h

// Counting the heaps we get from the pool.
    g_heap_count = 0;
// Maximum number of heaps in the pool.
// 64.
    g_heap_count_max = G_DEFAULT_PROCESSHEAP_COUNTMAX;
// The heap size.
// 32KB.
    g_heap_size = G_DEFAULT_PROCESSHEAP_SIZE;

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,     // pd 
        (int) pdindex,                    // entry
        (unsigned long) &pt_heappool[0],  // pt
        (unsigned long) heappool_pa,      // region base
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7
}

// ====================================================================
// 2mb, ring0, start = 0x30A00000.
// 2048 KB = (2 MB)

// Kernel-side
// #ps: This buffer is not used bacause we are not
// loading the module 0 here anymore.
static void __initialize_extraheap1(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_extraheap1 = 
        (unsigned long *) early_get_table_pointer_va();

// pa: ?
    paList[MM_COMPONENT_EXTRAHEAP1_PA] = (unsigned long) SMALL_extraheap1_pa;
    unsigned long extraheap1_pa = (unsigned long) SMALL_extraheap1_pa;

// va: 0x30A00000
    vaList[MM_COMPONENT_EXTRAHEAP1_VA] = (unsigned long) EXTRAHEAP1_VA;
    g_extraheap1_va = (unsigned long) EXTRAHEAP1_VA;

// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(EXTRAHEAP1_VA);
// size
    g_extraheap1_size = (1024 * 2); 
    mm_used_extraheap1 = (1024 * 2);

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
        (unsigned long) target_pd_va,       // pd 
        (int) pdindex,                      // entry
        (unsigned long) &pt_extraheap1[0],  // pt
        (unsigned long) extraheap1_pa,      // region base
        (unsigned long) ( PAGE_WRITE | PAGE_PRESENT ) );  // flags=3

    g_extraheap1_initialized = TRUE;
}

// 2mb, ring0, start = 0x30C00000.
// local worker
// used by the slab allocator.

// User-side
static void __initialize_extraheap2(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_extraheap2 = 
        (unsigned long *) early_get_table_pointer_va();

// pa
    paList[MM_COMPONENT_EXTRAHEAP2_PA] = (unsigned long) SMALL_extraheap2_pa;
    unsigned long extraheap2_pa = 
        (unsigned long) SMALL_extraheap2_pa;

// va: 0x30C00000
    vaList[MM_COMPONENT_EXTRAHEAP2_VA] = (unsigned long) EXTRAHEAP2_VA;
    g_extraheap2_va = (unsigned long) EXTRAHEAP2_VA;

// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(EXTRAHEAP2_VA);
// size
    mm_used_extraheap2 = (1024 * 2); 
    g_extraheap2_size = (1024 * 2);  

// IN:
// Endereço virtual do diretório de páginas.
// Índice da entrada no diretório indicado.
// Endereço virtual da tabela de páginas.
// Endereço físico da região de 2MB que queremos mapear.
// As flags usadas em todas as entradas da pagetable
// e na entrada do diretório de páginas.
    mm_fill_page_table( 
      (unsigned long) target_pd_va,       // pd 
      (int) pdindex,                      // entry
      (unsigned long) &pt_extraheap2[0],  // pt
      (unsigned long) extraheap2_pa,      // region base
      (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7

    g_extraheap2_initialized = TRUE;
}

// 2mb, ring3, start = 0x30E00000.
// used by the slab allocator.

// User-side
static void __initialize_extraheap3(void)
{
    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

    unsigned long *pt_extraheap3 = 
        (unsigned long *) early_get_table_pointer_va();

// pa
    paList[MM_COMPONENT_EXTRAHEAP3_PA] = (unsigned long) SMALL_extraheap3_pa;
    unsigned long extraheap3_pa = 
        (unsigned long) SMALL_extraheap3_pa;

// va: 0x30E00000
    vaList[MM_COMPONENT_EXTRAHEAP3_VA] = (unsigned long) EXTRAHEAP3_VA;
    g_extraheap3_va = (unsigned long) EXTRAHEAP3_VA;

// pd index
    int pdindex = (int) X64_GET_PDE_INDEX(EXTRAHEAP3_VA);
// size
    mm_used_extraheap3 = (1024 * 2); 
    g_extraheap3_size = (1024 * 2);  

    mm_fill_page_table( 
        (unsigned long) target_pd_va,       // pd 
        (int) pdindex,                      // entry
        (unsigned long) &pt_extraheap3[0],  // pt
        (unsigned long) extraheap3_pa,      // region base
        (unsigned long) ( PAGE_USER | PAGE_WRITE | PAGE_PRESENT ) );  // flags=7

    g_extraheap3_initialized = TRUE;
}

// ---------------------------
// mm_map_2mb_region_in_pd0:
// OUT: 0=OK -1=FAIL.
// #bugbug: 
// We can't map abouve this mark using mm_map_2mb_region_in_pd0().
// It's because we have  alimit of 512 entries of 2MB,
// that gives us the limit of 1024 MB

// ============================================================
// LIMITATION NOTICE:
//
// This allocator uses a single page directory with 512 entries.
// Each entry points to a page table, and each page table can map
// 2 MB of memory using 4 KB pages. That means:
//
//     512 entries × 2 MB = 1024 MB (1 GB)
//
// So the maximum addressable space with the current design is 1 GB.
// To expand beyond this limit, support for multiple directories
// (PDs/PDPTs) or a different paging strategy must be implemented.
// ============================================================

int 
mm_map_2mb_region_in_pd0_imp (
    unsigned long pa,
    unsigned long va, 
    unsigned long flags )
{
// #ps: It accepts flags.

    unsigned long _pa = (unsigned long) pa;
    unsigned long _va = (unsigned long) va;

    // #ps: In this case virtual and physical addresses are the same.
    unsigned long target_pd_va = (unsigned long) KERNEL_PD_PA;

// pt
// 0x00088000
    unsigned long *_pt = (unsigned long *) early_get_table_pointer_va();
    if ((void*) _pt == NULL){
        goto fail;
    }

// pd index:
    int pdindex = (int) X64_GET_PDE_INDEX(_va);
    if (pdindex < 0)
        goto fail;
    if (pdindex >= 512)
        goto fail;

    mm_fill_page_table( 
        (unsigned long) target_pd_va,  // pd 
        (int) pdindex,                 // entry
        (unsigned long) &_pt[0],       // pt
        (unsigned long) _pa,           // region base
        (unsigned long) flags );       // flags=1b

    return 0;  // ok

fail:
    return (int) -1;
}


// ============================================================
// LIMITATION NOTICE:
//
// This allocator uses a single page directory with 512 entries.
// Each entry points to a page table, and each page table can map
// 2 MB of memory using 4 KB pages. That means:
//
//     512 entries × 2 MB = 1024 MB (1 GB)
//
// So the maximum addressable space with the current design is 1 GB.
// To expand beyond this limit, support for multiple directories
// (PDs/PDPTs) or a different paging strategy must be implemented.
// ============================================================

int 
mm_map_2mb_region_in_pd0(
    unsigned long pa,
    unsigned long va )
{
// Ring 0 region
// + Only ring 0.
// + Only in the kernel's main page directory.

// Flags: 
// 0x1B = 0001 1011
// bit 4 - Cache desable
// bit 3 - Write-Through
// bit 2 - Kernel (Not user)
// bit 1 - Writeable  
// bit 0 - Present 

    unsigned long flags = (unsigned long) 0x1B;

    return (int) mm_map_2mb_region_in_pd0_imp(pa, va, flags);
}

// #test
// Map a 2MB page into the kernel PD using the VA to pick the slot
// va: virtual address you want to map
// phys_addr: physical base address of the 2MB frame
void map_kernel_va_2mb(unsigned long va, unsigned long phys_addr)
{
    unsigned long *pd = (unsigned long *) KERNEL_PD_PA;
    int pd_index = X64_GET_PDE_INDEX(va);

    // sanity checks
    if (!pd) return;
    if (pd_index < 0 || pd_index >= 512) return;
    if (phys_addr & 0x1FFFFF) {
        // must be aligned to 2MB
        return;
    }

    // PDE for 2MB page:
    // bits 51:21 = physical base address
    // bit 7 = PS (Page Size)
    // bits 0–2 = flags (present + writable)
    unsigned long entry = phys_addr | (1 << 7) | 0x3;

    pd[pd_index] = entry;
}

// #test
// Map a 2MB page into the kernel PD using the VA to pick the slot
// va: virtual address you want to map
// phys_addr: physical base address of the 2MB frame
void map_user_va_2mb(unsigned long va, unsigned long phys_addr)
{
    unsigned long *pd = (unsigned long *) KERNEL_PD_PA;
    int pd_index = X64_GET_PDE_INDEX(va);

    // sanity checks
    if (!pd) return;
    if (pd_index < 0 || pd_index >= 512) return;
    if (phys_addr & 0x1FFFFF) {
        // must be aligned to 2MB
        return;
    }

    // PDE for 2MB page:
    // bits 51:21 = physical base address
    // bit 7 = PS (Page Size)
    // bits 0–2 = flags (present + writable)
    unsigned long entry = phys_addr | (1 << 7) | 0x7;

    pd[pd_index] = entry;
}


// #test
// Map a 1GB page into the kernel PDPT using the VA to pick the slot
// va: virtual address you want to map
// phys_addr: physical base address of the 1GB frame
void map_kernel_va_1gb(unsigned long va, unsigned long phys_addr)
{
    unsigned long *pdpt = (unsigned long *) KERNEL_PDPT_PA;
    int pdpt_index = X64_GET_PDPE_INDEX(va);

    // sanity checks
    if (!pdpt) return;
    if (pdpt_index < 0 || pdpt_index >= 512) return;
    if (phys_addr & 0x3FFFFFFF) {
        // must be aligned to 1GB
        return;
    }

    // PDPTE for 1GB page:
    // bits 51:30 = physical base address
    // bit 7 = PS (Page Size)
    // bits 0–2 = flags (present + writable)
    unsigned long entry = phys_addr | (1 << 7) | 0x3;

    pdpt[pdpt_index] = entry;
}

// #test
// Map a 1GB page into the kernel PDPT using the VA 
// to pick the slot
// va: virtual address you want to map
// phys_addr: physical base address of the 1GB frame
void map_user_va_1gb(unsigned long va, unsigned long phys_addr)
{
    unsigned long *pdpt = (unsigned long *) KERNEL_PDPT_PA;
    int pdpt_index = X64_GET_PDPE_INDEX(va);

    // sanity checks
    if (!pdpt) 
        return;
    if (pdpt_index < 0 || pdpt_index >= 512) 
        return;
    if (phys_addr & 0x3FFFFFFF) {
        // must be aligned to 1GB
        return;
    }

    // PDPTE for 1GB page:
    // bits 51:30 = physical base address
    // bit 7 = PS (Page Size)
    // bits 0–2 = flags (present + writable)
    unsigned long entry = phys_addr | (1 << 7) | 0x7;

    pdpt[pdpt_index] = entry;
}


// PAGE TABLES
// Vamos criar algumas pagetables e apontá-las
// como entradas no diretório 'kernel_pd0'.
// Entries:
//   0 = Primeiros 2MB da memória RAM.
//   1 = Area em user mode que começa em 32MB da memória física.
// 384 = Imagem do kernel que começa em 1MB da memória física.
// 385 = frontbuffer. LFB.
// 386 = backbuffer. Começa na área de 16MB da memória física.
// 387 = Paged pool area.
// 388 = Heap pool.
// 389 = extraheap1
// 390 = extraheap2
// 391 = extraheap3. The window server image.


/*

//
// Classes of processes
//

Trusted/system processes:
    they inherit the full canonical kernel mappings (first GB), 
    including shared buffers, backbuffer, extra heaps, etc. 
    This makes them powerful and flexible.

Restricted/untrusted processes:
    they start from the same clone, but you deliberately strip out or 
    overwrite certain PDEs before loading CR3. For example, you can 
    clear the backbuffer mapping or remove extra heaps, so they don’t 
    have access to sensitive shared regions.

*/

// >>>> The canonical 1 GB virtual space <<<<
// Each PD covers 1 GB of virtual space. 
// And here we are using only the first PD.
static void __initialize_canonical_kernel_pagetables(void)
{
// Called by pagesInitializePaging().
// Install some pagetables into the 
// kernel page directory 0.

// Table pool used during the bootstrap.
// We will get tables from this reagion.

/*
    // Base
    BootstrapTablePoll.next_table_va = 
        ____DANGER_TABLE_POINTER_HEAP_BASE;

    // Limit
    // #ps: 
    // As the first mb is 1:1 identity mapped by the bootloder
    // we can find this address at x64gpa.h (for physical addresses)
    BootstrapTablePoll.limit_va = 
        ____DANGER_TRAMPOLINE_CODE_BASE;

    BootstrapTablePoll.initialized = TRUE;
*/

    __initialize_early_table_pool();


//
// 0 - 0mb mark - VA
//

// --------------------------
// 0x00000000 → 0x001FFFFF → Ring 0 area
// va=0          | Ring 0 area.
    __initialize_ring0area();


// --------------------------
// 0x00200000 → 0x003FFFFF → Ring 3 area
// va=0x00200000 | Ring 3 area.
    __initialize_ring3area();


// 0x00400000 → 0x0FFFFFFF → free gap (~252 MB, prime candidate for new mappings)
// There are some free virtual addresses here
// 0x00400000 → 0x0FFFFFFF → free gap 
// 252 MB of contiguous free virtual space.

    // #ps
    // >> It's working <<
    // We can map a lot of space here using this method.

    // #test
    // map_kernel_va_2mb(0x00400000, 0x00400000);
    // ...
    // map_kernel_va_2mb(0x0E000000, 0x0E000000);
    // ...


// ------------------------
// #test
// Create a set of user mode 2mb shared buffer
// that can be used as canvases for the compositor.
// 252/2 = 126

// #bugbug
// We are using some address that was already reserved for future use.
// and if this thing grows it will overlay the area used for tables.

    int CanvasSlot = 0;
    for (CanvasSlot=0; CanvasSlot<100; CanvasSlot++)
    {

        //map_user_va_2mb(
        //    0x00400000 + (0x200000 * CanvasSlot),    // va
        //    0x00400000 + (0x200000 * CanvasSlot)     // pa
        //);

        map_user_va_2mb(
            HEAPPOOL_BASE_VA + (0x200000 * CanvasSlot),    // va
            HEAPPOOL_BASE_PA + (0x200000 * CanvasSlot)     // pa
        );

    };

    // Initialization:
    // Set the base pointer for the heap used by our new allocator.
    
    // shmm_user_heap_initialize(0x00400000);
    shmm_user_heap_initialize(HEAPPOOL_BASE_VA);

// ------------------------


//
// 0x10000000 - 256mb mark - VA
//

// 0x10000000 → ... → Ring 0 module (mapped with your new method)
// 10 MB for now
// 0x10000000 → 0x1FFFFFFF
// kernel-size 

    if (CONFIG_TEST_MMBLOCK00 == 1)
    {
        // 256mb mark - free

        // ok its working
        //mm_map_2mb_region_in_pd0(0x10000000,0x10000000);
        //mm_map_2mb_region_in_pd0(0x10200000,0x10200000);
        //mm_map_2mb_region_in_pd0(0x10400000,0x10400000);
        //mm_map_2mb_region_in_pd0(0x10600000,0x10600000);
        //mm_map_2mb_region_in_pd0(0x10800000,0x10800000);
        // ...

        // #test
        // Doing the same thing as above, but using a different method
        // MOD0_BASE_ADDRESS_VA = 0x10000000
        // size = (2MB * 5)
        // MOD0_BUFFER_SIZE_IN_BYTES
        // see: mod.h and mod.c
        map_kernel_va_2mb(0x10000000, 0x10000000);
        map_kernel_va_2mb(0x10200000, 0x10200000);
        map_kernel_va_2mb(0x10400000, 0x10400000);
        map_kernel_va_2mb(0x10600000, 0x10600000);
        map_kernel_va_2mb(0x10800000, 0x10800000);
        // ...


        mm_used_module0 = (1024 * 2 * 5); // 2MB * 5
    }


// #ps: 
// We can extend the main ring 0 module here untill the limit.


//
// 0x20000000 - 512mb mark - VA
//

// 10 MB for now.
// 0x20000000 → 0x2FFFFFFF

// Flags: 
// 0x1F = 0001 1111
// bit 4 - Cache desable
// bit 3 - Write-Through
// bit 2 - Kernel (Not user)
// bit 1 - Writeable  
// bit 0 - Present 

// User-side
    if (CONFIG_TEST_MMBLOCK00 == 1)
    {
        // If 512mb mark became the new backbuffer
        __initialize_new_backbuffer_in_512mb_mark();
    }

// #ps: 
// We can extend the backbuffer here untill the limit

//
// 0x30000000 - 768mb mark - VA
//

// --------------------------
// 0x30000000 → Kernel image region
// va=0x30000000 | kernel image region.
    __initialize_kernelimage_region();



    // --------------------------
// 0x30200000 → First part for the Frontbuffer
// va=0x30200000 

    if (CONFIG_USE_NEW_FRONTBUFFER == 1){
        __initialize_new_frontbuffer();
    } else {
        //__initialize_frontbuffer();
    }

// 0x30400000 → Second part  the frontbuffer
// va=0x30400000 


// --------------------------
// 0x30600000 → Paged pool
// va=0x30600000 | Paged pool.
    __initialize_pagedpool();

// --------------------------
// 0x30800000 → Heap pool
// va=0x30800000 | Heap pool.
    __initialize_heappool();

// -----------------------------------
// 0x30A00000 → Extra heap 1
// Extraheap 1: Used by the kernel module.
// va=0x30A00000 | Extra heap 1.
    __initialize_extraheap1();

// -----------------------------------
// 0x30C00000 → Extra heap 2
// New paged pool: //  It uses the extraheap2 and 3.
// Extraheap 2 and 3: Used by the slab allocator.
// va=0x30C00000 | Extra heap 2.
    __initialize_extraheap2();
// 0x30E00000 → Extra heap 3
// va=0x30E00000 | Extra heap 3.
    __initialize_extraheap3();
// Criado com dois blocos consecutivos de 2mb cada, previamente alocados.
// see: slab.c
    slab_initialize();


//
// #important
// Some device drivers are using virtual addresses probably here in this area.
//

// ...
// There is more free space here


// --------------------------------------------------
// Area for the buffers needed by the compositor for canvases.

    if (CONFIG_USE_SHBUFFER_FOR_CANVAS == 1)
    {


        //
        // #bugbug
        //
        // >>> WE NEED MORE SPACE MEMORY FOR THE WORKER THAT PICK MEMORY SPACE
        //     FOR THE PAGE TABLE NEEDED FOR MAPPING.
        //


    // 0x0000000036000000 - SHBUFFER_BASE_VA

        //mm_map_2mb_region_in_pd0_imp(0x0000000036000000,0x0000000036000000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036200000,0x0000000036200000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036400000,0x0000000036400000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036600000,0x0000000036600000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036800000,0x0000000036800000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036A00000,0x0000000036A00000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036C00000,0x0000000036C00000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000036E00000,0x0000000036E00000,0x1F);
        // 
        //mm_map_2mb_region_in_pd0_imp(0x0000000037000000,0x0000000037000000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037200000,0x0000000037200000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037400000,0x0000000037400000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037600000,0x0000000037600000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037800000,0x0000000037800000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037A00000,0x0000000037A00000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037C00000,0x0000000037C00000,0x1F);
        //mm_map_2mb_region_in_pd0_imp(0x0000000037E00000,0x0000000037E00000,0x1F);
        // ...

        // See: mm.c and mm.h
        //int it=0;
        //for (it=0; it<2; it++)
            //shbufferList[it] = 0;

        //shbufferList[0] = 0x0000000036000000;
        //shbufferList[1] = 0x0000000036200000;
        //shbufferList[2] = 0x0000000036400000;
        //shbufferList[3] = 0x0000000036600000;
        //shbufferList[4] = 0x0000000036800000;
        //shbufferList[5] = 0x0000000036A00000;
        //shbufferList[6] = 0x0000000036C00000;
        //shbufferList[7] = 0x0000000036E00000;

        /*
        shbufferList[8]  = 0x0000000037000000;
        shbufferList[9]  = 0x0000000037200000;
        shbufferList[10] = 0x0000000037400000;
        shbufferList[11] = 0x0000000037600000;
        shbufferList[12] = 0x0000000037800000;
        shbufferList[13] = 0x0000000037A00000;
        shbufferList[14] = 0x0000000037C00000;
        shbufferList[15] = 0x0000000037E00000;
        */


    }
// --------------------------------------------------

/*
// Mapping 2MB pages - Its working <<<<
    map_kernel_va_2mb(0x0000000038000000, 0x0000000038000000);
    map_kernel_va_2mb(0x000000003A000000, 0x000000003A000000);
    map_kernel_va_2mb(0x000000003C000000, 0x000000003C000000);
    map_kernel_va_2mb(0x000000003E000000, 0x000000003E000000);
*/

// #important:
// 0x3FFFFFFF is our limit for now, because
// we are using only the first PD.

//
// 0x40000000 - 1024mb mark - VA
//

// #bugbug: 
// We can't map abouve this mark using mm_map_2mb_region_in_pd0().
// It's because we have  alimit of 512 entries of 2MB,
// that gives us the limit of 1024 MB
// #todo: We need to use another allocator.

/*
    if (CONFIG_TEST_MMBLOCK00 == 1)
    {
    }
*/



    __initialize_permanent_table_pool();
}


//
// #
// INITIALIZATION
//

// pagesInitializePaging:
// Main routine.
// This routine initializes the paging infrastructure.
// Initalizing the paging support.
// Mapping the static system areas.
// Called in mm.c

int pagesInitializePaging(void)
{
    register unsigned int i=0;

    //debug_print("pagesInitializePaging:\n");

    // #todo
    int has_1gb_pages = (int) x64mm_has_1gb_pages();

// RAM usage management:
// Initialize global variables with the value 0 for safety.
    __initialize_ram_usage_varables();


//
// #test
// Mapping 1:1 identity low are before implementing the 
// mapping of the canonical 1GB region.
// #todo: 
// Remember. We still need to handle the memory mapped by the boot loader 
// and this is a way of clean up the mess into this low area.       
//

// Only the first 2 MB
//    map_kernel_va_2mb(0,0);

/*
// #test OK (Not needed)
// Mapping some 2MB pages
    map_kernel_va_2mb(0,0);
    map_kernel_va_2mb(0x200000, 0x200000);
    map_kernel_va_2mb(0x400000, 0x400000);
    map_kernel_va_2mb(0x600000, 0x600000);
    // ...
*/


//
// Goal for the GB areas:
// + Step 1) First GB (0x00000000 → 0x3FFFFFFF) → Canonical kernel area
// + Step 2) Second GB (0x40000000 → 0x7FFFFFFF) → Dynamic allocations
// + ...
//

// Step 1:
// First GB (0x00000000 → 0x3FFFFFFF) → Canonical kernel area
// First PD
    __initialize_canonical_physical_regions();

// Step 2:
// #todo
// Second GB (0x40000000 → 0x7FFFFFFF) → Dynamic allocations
// Second PD
    // ...

// Step 3:
// ...

// =========================================================

//
// pml4
//

// 0x0009C000 = Kernel pml4
// 9 9 9 9 12
// Agora as tabelas possuem 512 entradas,
// pois é isso o que dá pra ter com apenas 9 bits.
// #todo
// Precisamos encontra espaço na memória para kernel_pml4 e kernel_pdpt0.
// Precisamos criar 'worker functions' para essas rotinas repetitivas.
// See:
// gpa.h for some physical addresses.
// =====================================
// Levels: PML4, PDPT, PD, PT
// PML4 - Page Map Level 4
// PDPT - Page Directory Pointer Table
// PD   - Page Directory
// PT   - Page Table


// 0x0009C000va = 0x0009C000pa
// This is because physical and virtual address 
// are the same below 1 MB.
// See: x64gpa.h

    gKernelPML4Address = (unsigned long) KERNEL_PML4_VA;

// See: x64gva.h
// level 4: 0x000000000009C000
// level 3: 0x000000000009B000
// level 2: 0x000000000009A000
// level 1: There is a lot of page tables for level 1

    unsigned long *kernel_pml4  = (unsigned long *) KERNEL_PML4_PA;
    unsigned long *kernel_pdpt0 = (unsigned long *) KERNEL_PDPT_PA;
    unsigned long *kernel_pd0   = (unsigned long *) KERNEL_PD_PA;


//
// Saving the data
//

// Saving some info used by the kernel to handle 
// the memory he needs.
// See:
// x64mmm.h
// x64gva.h

    // pml4
    kernel_mm_data.pml4_va = (unsigned long) kernel_pml4;
    kernel_mm_data.pml4_pa = (unsigned long) KERNEL_PML4_PA;

    // pdpt0
    kernel_mm_data.pdpt0_va = (unsigned long) kernel_pdpt0;
    kernel_mm_data.pdpt0_pa = (unsigned long) KERNEL_PDPT_PA;

    // pd0
    kernel_mm_data.pd0_va = (unsigned long) kernel_pd0;
    kernel_mm_data.pd0_pa = (unsigned long) KERNEL_PD_PA;

    kernel_mm_data.used = TRUE;
    kernel_mm_data.magic = 1234; 


// Check
// #bugbug: x_panic is not available yet.

    if ( kernel_mm_data.pml4_va  == 0 || 
         kernel_mm_data.pml4_pa  == 0 ||
         kernel_mm_data.pdpt0_va == 0 || 
         kernel_mm_data.pdpt0_pa == 0 ||
         kernel_mm_data.pd0_va   == 0 || 
         kernel_mm_data.pd0_pa   == 0 )
    {
        debug_print ("pagesInitializePaging: Invalid kernel_mm_data\n");
        x_panic     ("pagesInitializePaging: Invalid kernel_mm_data\n");
    }

//
// SYSTEM MEMORY - PAGED POOLS 
//

//Criaremos por enquanto apenas uma pagetable com mem�ria paginada.
//unsigned long *paged_page_table = (unsigned long *) ??;  //BUFFER_PAGETABLE.	

// Message. (verbose).

// fast check
// #bugbug: x_panic is not available yet.

    //if( framebuffer_pa == 0 )
        //x_panic("mmSetupPaging: framebuffer_pa");

// # DIRECTORIES
// Preenchendo todo o diret�rio de p�ginas do kernel com p�ginas 
// n�o presentes. Usando um endere�o nulo de p�gina.
// Inicializando quatro diret�rios.
// o bit 7 da entrada permanece em 0, 
// indicando que temos p�ginas de 4KB.
// kernel
// Diret�rio de p�ginas do processo kernel.
// 0 no bit 2 indica qual level ??
// 010 em bin�rio.
// #importante:
// O endere�o f�sico e virtual s�o iguais para essa tabela.

//
// ==================================================
//

// Clear levels 4, 3 and 2.
// Páginas não presentes, pode ler e escrever.

// Clear level 4
    for ( i=0; i < 512; i++ ){
        kernel_pml4[i] = (unsigned long) 0 | PAGE_WRITE;
    };

// Clear level 3
    for ( i=0; i < 512; i++ ){
       kernel_pdpt0[i] = (unsigned long) 0 | PAGE_WRITE;
    };

// Clear level 2
    for ( i=0; i < 512; i++ ){
        kernel_pd0[i] = (unsigned long) 0 | PAGE_WRITE;
    };

//
// ============================
//

// #bugbug
// Estaríamos dizendo que todas as entradas do primeiro diretorio
// estão em ring0, e que todas as entradas do primeiro pdpt
// também estão?

// pd >> pdpt
// Pointing the 'page directory' address 
// at the first entry in the 'page directory pointer table'.

// Páginas presentes, pode ler e escrever, user mode.
// flags=7
    kernel_pdpt0[0] = 
        (unsigned long) &kernel_pd0[0];
    kernel_pdpt0[0] = 
        (unsigned long) ( kernel_pdpt0[0] | PAGE_USER | PAGE_WRITE | PAGE_PRESENT );

// pdpt >> pml4
// Pointing the 'page directory pointer table' address 
// at the first entry in the kernel_pml4.

// Páginas presentes, pode ler e escrever, user mode.
// flags=7
    kernel_pml4[0] = 
        (unsigned long) &kernel_pdpt0[0];
    kernel_pml4[0] = 
        (unsigned long) ( kernel_pml4[0] | PAGE_USER | PAGE_WRITE | PAGE_PRESENT );

// #test: (Remapping)
// Páginas presentes, pode ler e escrever, user mode.
// flags=7

//    kernel_pml4[511] = 
//        (unsigned long) &kernel_pdpt0[0];
//    kernel_pml4[511] = 
//        (unsigned long) ( kernel_pml4[511] | PAGE_USER | PAGE_WRITE | PAGE_PRESENT );


// Initialize kernel page tables

    __initialize_canonical_kernel_pagetables();

    if (MemorySizeInfo.Total == 0)
    {
        debug_print ("pagesInitializePaging: [FIXME] We need the MemorySizeInfo.Total\n");
        
        // #bugbug: Verbose is not available yet.
        // while(1){}

        // #todo:
        // We can create a flag in order to report this error.
    }

// ------
// Initialize frame table.
// It depends on the size of the physical memory.
// It starts at mark of 128MB and goes untill
// the mark of almost 256MB.
// So this routine needs to check if we have memory
// enough for this operation.
// see: mmft.c

    I_initialize_frame_table();

// ---------------------------------
// #todo
// Let's try to map something more if have 
// free memory for that.

// #warning
// Start at 256MB mark, 
// it's because the frame table does no reach that mark.
// It almost did.
// __256MB_MARK_PA


// ...

// ==============================================

// ---- Last thing ----
// Setup memory usage.
// This moment we're gonna know how much memory was mapped
// and how much memory we still have available.
    __mmSetupMemoryUsage();

// ==============================================

    //debug_print("pagesInitializePaging: [DANGER] Load cr3\n");

// pae
    //printk ("SetUpPaging: __enable_pae\n");

    //isso ja foi feito no bl.
    //__enable_pae();

    //while(1){}

// Load it in cr3.
    //printk ("SetUpPaging: load_pml4_table\n");

// #importante
// O kernel já está em long mode,
// a única coisa que precisamos fazer é
// carregar o cr3, mas acho que agora usaremos
// endereços de 64bit?

// Isso precisa ser um endereço físico.
// Existe identidade.
// Esse é um ponteiro para uma região da memória abaixo de 1MB.

    //load_pml4_table( (void *) &kernel_pml4[0] );
    load_pml4_table(kernel_mm_data.pml4_pa);

//-----------------------------------------------------

// Done:
// Ok, nesse momento estamos usado um novo
// espaço de endereçamento do kernel.
// #todo
// + Agora podemos usar os endereços virtuais
//   configurados nessa rotina.
// + Agora podemos limpar os buffers e heaps
//   criados logo acima. Pois no momento em que foram criados
//   não era possível limpá-los pois não havíamos
//   setado um novo pml4 no cr3.

// #test
// Cleaning buffers.
// #danger: 
// + If we clear a wrong address. 
// + If overflow.
    //size_t _size_in_kb=0;
    //size_t _size_in_bytes=0;

/*
// Clear the extraheap 1
    _size_in_kb = 
        (size_t) (g_extraheap1_size & 0xFFFFFFFF);
    _size_in_bytes =
        (size_t) (_size_in_kb/1024);
    memset( EXTRAHEAP1_VA, 0, _size_in_bytes );
*/

/*
// Clear the extraheap 2
    _size_in_kb = 
        (size_t) (g_extraheap2_size & 0xFFFFFFFF);
    _size_in_bytes =
        (size_t) (_size_in_kb/1024);
    memset( EXTRAHEAP2_VA, 0, _size_in_bytes );
*/

/*
// Clear the extraheap 3
    _size_in_kb = 
        (size_t) (g_extraheap3_size & 0xFFFFFFFF);
    _size_in_bytes =
        (size_t) (_size_in_kb/1024);
    memset( EXTRAHEAP3_VA, 0, _size_in_bytes );
*/

/*
// Clear the paged pool.
    _size_in_kb = 
        (size_t) (mm_used_pagedpool & 0xFFFFFFFF);
    _size_in_bytes =
        (size_t) (_size_in_kb/1024);
    memset( PAGEDPOOL_VA, 0, _size_in_bytes );
*/


    // ==============================================
    //printk ("SetUpPaging: cpuSetMSR\n");
    
    // #todo
    // long mode exige uma configuração usando msr.
    //int msrStatus = FALSE;
    //msrStatus = cpuHasMSR();
    //in: MSR, LO, HI
    //cpuSetMSR( 0xC0000080, 0x100, 0 );

    // #debug
    //while(1){
    //    asm ("cli");
    //}

    return 0;  // OK

fail:
    return (int) -1;
}

//
// End
//

