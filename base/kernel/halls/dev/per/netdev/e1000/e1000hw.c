// e1000hw.c
// e1000 Intel nic driver.
// This part of the driver interacts directly with the hardware.
// Created by Fred Nora.

// Credits: 
// Chicago OS 32bit, (BSD 2 LICENSE), Italo Matias.
// ...

// #ps:
// It's running on Virtualbox for these chips:
// + Intel PRO/1000 MT Desktop (82540EM) PCI ID 8086:100E
// + Intel PRO/1000 T Server (82543GC) — PCI ID 8086:1004 
// #bugbug:
// Does NOT work on ICH9 chipset (interrupt storm during init).
// See __e1000_enable_interrupt() — IMS mask is too broad (0x1F6DC | 0xFB),
// likely unmasking LSC/RXO/RXDMT0 before boot's interrupt sequencing is ready.


/*
Key steps involved:

PCI Configuration Access:
Locate the NIC device using PCI configuration space.
Read the Base Address Register (BAR) 0 to obtain the physical base address 
of the device's memory-mapped region.

Memory Mapping:
Allocate a virtual memory region of appropriate size.
Map the physical address range obtained from BAR 0 to the allocated 
virtual memory region using the operating system's memory management functions.

Accessing Device Registers:
Use the mapped virtual addresses to access the device's registers and memory.
*/

#include <kernel.h>

static int e1000_initialized = FALSE;

// see: nicintel.h
struct intel_nic_info_d  *currentNIC;

int e1000_irq_count=0;
unsigned long gE1000InputTime=0;
unsigned long gE1000OutputTime=0;

// Counters.
static unsigned long e1000_tx_counter=0;
static unsigned long e1000_rx_counter=0;

// =======================================

static void __e1000_on_transmit(void);
static void __e1000_on_receive(void);

static void __e1000_on_receive_is_at_minimum(void);
static void __e1000_on_transmit_is_low(void);

static int
__e1000hw_IRQ_imp (
    struct intel_nic_info_d *dev );

// NIC device handler
static int DeviceInterface_e1000(void);

static uint32_t 
__E1000ReadCommand ( 
    struct intel_nic_info_d *d, 
    uint16_t addr );

static void 
__E1000WriteCommand ( 
    struct intel_nic_info_d *d, 
    uint16_t addr, 
    uint32_t val );

static uint16_t 
__e1000_read_phy(struct intel_nic_info_d *d, uint32_t reg);

static void 
__e1000_write_phy(struct intel_nic_info_d *d, uint32_t reg, uint16_t val);

static uint32_t 
__E1000ReadEEPROM ( 
    struct intel_nic_info_d *d, 
    uint8_t addr );

static unsigned long 
__E1000AllocCont ( 
    uint32_t amount, 
    unsigned long *virt );

static int 
__mapping_nic1_device_address(
    unsigned long pa,
    unsigned long va);

static void __e1000_enable_interrupt(struct intel_nic_info_d *nic_info);
static void __e1000_setup_irq (int irq_line);
static void __initialize_tx_support(struct intel_nic_info_d *d);
static void __initialize_rx_support(struct intel_nic_info_d *d);
static int __e1000_reset_controller(struct intel_nic_info_d *d);

// Link state
static void __e1000_detect_link_info(struct intel_nic_info_d *d);
static void __e1000_linkup(struct intel_nic_info_d *d);
static void __e1000_linkdown(struct intel_nic_info_d *d);
static void __e1000_handle_link_up(struct intel_nic_info_d *d);
static void __e1000_handle_link_down(struct intel_nic_info_d *d);

// =====================

void e1000hw_show_info(void)
{
    printk("e1000 NIC info:\n");

//
//  currentNIC
//

    if ((void*) currentNIC == NULL){
        printk ("currentNIC fail\n");
    }
    if ((void*) currentNIC != NULL)
    {
        if (currentNIC->magic != 1234)
            printk ("currentNIC validation\n");

        if (currentNIC->link_state == TRUE)
            printk("Link is UP\n");

        // ...
    }

// Counters
    printk("Counters: TX={%d} RX={%d}\n",
        e1000_tx_counter, e1000_rx_counter );

// ...
}

// Return pointer to NIC's MAC address
unsigned char *e1000hw_get_mac_address(struct intel_nic_info_d *dev)
{
    if ((void*) dev == NULL)
        return NULL;
    if (dev->magic != 1234)
        return NULL;

    return (unsigned char *) dev->mac_address;
}



// Read from memory mapped register
static uint32_t 
__E1000ReadCommand ( 
    struct intel_nic_info_d *d, 
    uint16_t addr )
{
    //if ( (void*) d == NULL ) { return 0; }
    unsigned long address = (d->registers_base_address + addr);

// Return a 32bit value
    return *( (volatile unsigned int *) address );
}

// Write to memory mapped register.
static void 
__E1000WriteCommand ( 
    struct intel_nic_info_d *d, 
    uint16_t addr, 
    uint32_t val )
{
    //if ( (void*) d == NULL ) { return; }
    unsigned long address = (d->registers_base_address + addr);
    *( (volatile unsigned int *) address ) = val;
}

// Read a 16-bit value from a PHY register via MDIC
// reg = PHY register address (0-31)
// Returns the 16-bit value, or 0 on timeout/error
static uint16_t 
__e1000_read_phy(struct intel_nic_info_d *d, uint32_t reg)
{
    uint32_t mdic;
    volatile uint32_t timeout;

    if ((void*) d == NULL)
        return 0;
    if (d->magic != 1234)
        return 0;

    // Build MDIC command:
    // bits 20:16 = register address
    // bit 21     = PHY address (usually 1)
    // bits 27:26 = op-code (2 = read)
    mdic = ((reg & 0x1F) << 16) |
           (1 << 21) |
           (2 << 26);

    __E1000WriteCommand(d, 0x20, mdic);   // REG_MDIC = 0x20

    // Wait for Ready bit (bit 28)
    timeout = 1000;
    while (!(__E1000ReadCommand(d, 0x20) & (1 << 28)))
    {
        if (--timeout == 0)
            return 0;   // timeout
    }

    return (uint16_t)(__E1000ReadCommand(d, 0x20) & 0xFFFF);
}

// Write a 16-bit value to a PHY register via MDIC
// reg  = PHY register address (0-31)
// val  = 16-bit value to write
static void 
__e1000_write_phy(struct intel_nic_info_d *d, uint32_t reg, uint16_t val)
{
    uint32_t mdic;
    volatile uint32_t timeout;

    if ((void*) d == NULL)
        return;
    if (d->magic != 1234)
        return;

    // Build MDIC command:
    // bits 15:0  = data
    // bits 20:16 = register address
    // bit 21     = PHY address (usually 1)
    // bits 27:26 = op-code (1 = write)
    mdic = (val & 0xFFFF) |
           ((reg & 0x1F) << 16) |
           (1 << 21) |
           (1 << 26);

    __E1000WriteCommand(d, 0x20, mdic);   // REG_MDIC = 0x20

    // Wait for Ready bit (bit 28)
    timeout = 1000;
    while (!(__E1000ReadCommand(d, 0x20) & (1 << 28)))
    {
        if (--timeout == 0)
            return;   // timeout
    }
}

static uint32_t 
__E1000ReadEEPROM ( 
    struct intel_nic_info_d *d, 
    uint8_t addr )
{
    uint32_t data=0;

// ??
// 00010h EECD EEPROM/Flash Control/Data Register

// ??
// 14H

// #todo
// Check the pointer validation.
    //if ( (void*) d == NULL )
        //return 0;

	// We have the EEPROM?
 
	//#debug
	//printk("E1000ReadEEPROM:\n");

    // Yes :)
    if (d->has_eeprom == TRUE){
        __E1000WriteCommand( d, 0x14, 1 | (addr << 8) );

        // #bugbug: Hang?
        while (( (data = (uint32_t) __E1000ReadCommand ( d, 0x14)) & 0x10 ) != 0x10 )
        {
        };

    // Nope ...
    } else if (d->has_eeprom == FALSE){
        __E1000WriteCommand ( d, 0x14, 1 | (addr << 2) );

        //#bugbug: Hang?
        while (( (data = (uint32_t) __E1000ReadCommand(d, 0x14)) & 0x01 ) != 0x01 )
        {
        };
    };

// Return a 32bit value
// #ps: Masking some bits
    return (uint32_t) ((data >> 16) & 0xFFFF); 
}

/*
 * E1000AllocCont: ??
 *     Retorna o endereço físico e 
 * coloca o virtual em *virt
 * ah ... então eu vou alocar usando endereços virtuais
 * ... e traduzir para físico 
 * ... colocar o virtual em *virt e retornar o físico.
 */
// Precisamos de um endereço fisico.
// + alocamos um endereço virtual
// + convertemos para fisico
// IN:  size, return virtual address.
// OUT: physical address

static unsigned long 
__E1000AllocCont ( 
    uint32_t amount, 
    unsigned long *virt )
{
    unsigned long va=0;
    unsigned long pa=0;

// #bugbug
// What is the limit for this value?

    if (amount == 0){
        panic("__E1000AllocCont: amount\n");
    }

// ============
// va
    va = (unsigned long) kmalloc((size_t) amount);
    *virt = va;  // Return virtual value
    if (*virt == 0){
        panic("__E1000AllocCont: va allocation\n");
    }
    memset(va, 0, amount);
    //#debug
    //printk("va=%x\n",va);

// ============
// pa
// ps: Using the kernel page directory.
// see: 

    pa = (unsigned long) virtual_to_physical (
            va, gKernelPML4Address ); 

    if (pa == 0){
        panic ("__E1000AllocCont: [FAIL] pa\n");
    }
    
// #bugbug: 
// Check if it's producing an invalid address, above the 2MB mark.

    // printk("pa=%x\n",pa);
    // while(1){}

// Return physical value
    return (unsigned long) pa;
}

// Enable interrupt
static void __e1000_enable_interrupt(struct intel_nic_info_d *nic_info)
{
    uint32_t value=0;

    if ((void*) nic_info == NULL){
        panic("__e1000_enable_interrupt: nic_info\n");
    }

// Set the IMS, Interrupt Mask Set/Read.
    __E1000WriteCommand(nic_info, REG_INTERRUPT_MASK_SET, 0x1F6DC);
// Update the lower bits
    __E1000WriteCommand(nic_info, REG_INTERRUPT_MASK_SET, 0xFF & ~4);

// Drag the ICR, Interrupt Cause Read.
    value = (uint32_t) __E1000ReadCommand(nic_info, 0xC0);
}

static void __e1000_detect_link_info(struct intel_nic_info_d *d)
{
    uint32_t status;
    uint32_t val;

    if (!d)
        return;
    if (d->magic != 1234)
        return;

    status = __E1000ReadCommand(d, REG_STATUS);

// -------------------------------
// Bit 1 = Link Up
    val = status & (1 << 1);

    if (val) {
        d->link_state = 1;
        //printk("Link state: UP\n");
    } else {
        d->link_state = 0;
        //printk("Link state: DOWN\n");
    }

// -------------------------------
// Bits 6-7 = Speed
    val = (status >> 6) & 0x3;

    switch (val) 
    {
        case 0: d->speed = 10;    break;
        case 1: d->speed = 100;   break;
        case 2: d->speed = 1000;  break;
        default: 
            d->speed = 0; 
            break;
    }

// -------------------------------
// Bit 8 = Duplex
    val = status & (1 << 8); 

    if (status & (1 << 8)){
        d->duplex = 1;
    } else {
        d->duplex = 0;
    }

    // #debug
    //printk("Link=%s, Speed=%d Mbps, Duplex=%s\n",
        //d->link_state ? "UP" : "DOWN",
        //d->speed,
        //d->duplex ? "Full" : "Half");
}


// __e1000_linkup:
// Reads the CTRL register (offset 0x0).
// Sets bit 6 (SLU – Set Link Up).
// This is the software telling the NIC: “force link up if possible.”
// But the PHY (physical layer) decides if 
// the cable is present and negotiation succeeds.
// If the cable is plugged, the PHY reports carrier, and 
// the NIC transitions to link up. 
// If not, the bit is set but the link won’t actually come up.

static void __e1000_linkup(struct intel_nic_info_d *d)
{
    uint32_t val;
    uint16_t phy_ctrl;
    unsigned short Device = 0;

    if ((void*) d == NULL)
        return;
    if (d->magic != 1234)
        return;

    if (d->pci != NULL)
    {
        Device = (unsigned short) d->pci->Device;
    }

    if (Device == 0x100E || Device == 0x1004)
    {
        // Classic force-link-up (SLU)
        val = (uint32_t) __E1000ReadCommand(d, REG_CTRL);
        __E1000WriteCommand(d, REG_CTRL, (val | 0x40));   // set SLU
    } 
    else 
    {
        // For newer chips: restart auto-negotiation on the PHY
        // (skip for classic 82540EM / 82543GC if you prefer)
        phy_ctrl = __e1000_read_phy(d, 0);          // BMCR
        __e1000_write_phy(d, 0, phy_ctrl | 0x1200); // Auto-Neg Enable + Restart

        // Classic force-link-up (SLU)
        val = (uint32_t) __E1000ReadCommand(d, REG_CTRL);
        __E1000WriteCommand(d, REG_CTRL, (val | 0x40 | 0x20));   // set SLU    
    }

    // printk("__e1000_linkup: done\n");
}

// __e1000_linkdown:
// Reads the CTRL register (offset 0x0).
// Clears bit 6 (SLU – Set Link Up).
// This tells the NIC: “force link down.”
static void __e1000_linkdown(struct intel_nic_info_d *d)
{
    uint32_t val=0;

    //printk("__e1000_linkdown:\n");

    if ((void*) d == NULL)
        return;
    if (d->magic != 1234)
        return;

// CTRL - Device Control Register
// 0x40 = bit 6 = SLU

    val = (uint32_t) __E1000ReadCommand(d, REG_CTRL);
    __E1000WriteCommand(d, REG_CTRL, val & ~0x40);

    //printk("__e1000_linkdown: Done\n");
}

static void __e1000_handle_link_up(struct intel_nic_info_d *d)
{
    if ((void*) d == NULL)
        return;
    if (d->magic != 1234)
        return;

    // Update state
    d->link_state = 1;
    printk("__e1000_handle_link_up: Link is UP\n");

    // Reuse existing linkup routine
    __e1000_linkup(d);

// #todo:
// We can do some system notification now

}

static void __e1000_handle_link_down(struct intel_nic_info_d *d)
{
    if ((void*) d == NULL)
        return;
    if (d->magic != 1234)
        return;

    d->link_state = 0;
    printk("__e1000_handle_link_down: Link is DOWN\n");

    __e1000_linkdown(d);

// #todo:
// We can do some system notification now

    // Optional: stop TX queues safely
    // d->tx_cur = 0;
}

// 00400h - Transmit Control Register
static void __initialize_tx_support(struct intel_nic_info_d *d)
{
    register int i=0;

    if ((void*) d == NULL){
        panic("__initialize_tx_support: d\n");
    }

    //printk("[1]:\n");

// And alloc the phys/virt address of the transmit buffer
// tx_descs_phys conterá o endereço físico e
// legacy_tx_descs conterá o endereço virtual.
// IN:  size, return virtual address.
// OUT: physical address

    //unsigned long tx_address = 
    //    (unsigned long) &d->legacy_tx_descs; //#wrong
    //unsigned long tx_address=0; //#bugbug not used  //va
    //printk("tx_address=%x\n",tx_address);
 
// Vamos alocar memória e pagarmos seu endereço físico.
// Retorna um endereço virtual em tx_address e 
// o físico no retorno da função.

    uint32_t size_all_tx_desc = 
        (uint32_t) ((sizeof(struct legacy_tx_desc) * 8) +16);

// VA in d->legacy_tx_descs.
// PA in d->tx_descs_phys.
    d->tx_descs_phys = 
        (unsigned long) __E1000AllocCont ( 
               size_all_tx_desc, 
               (unsigned long *)(&d->legacy_tx_descs) );

    if (d->tx_descs_phys == 0){
        panic ("__initialize_tx_support: d->tx_descs_phys\n");
    }

    //printk("[2]:\n");

// tx
// tmp physical address.
    unsigned long tmp_txaddress_pa=0;

    for ( i=0; i<E1000_NUM_TX_DESC; i++ )
    {
        // Alloc the phys/virt address of this transmit desc
        // alocamos memória para o buffer, 
        // salvamos o endereço físico do buffer e 
        // obtemos o endereço virtual do buffer.
        // IN:  size, return virtual address.
        // OUT: physical address
        // Vamos alocar memória e pegar seu endereço físico.
        // 8 buffers para envio.
        // O endereço virtual fica salvo no array de ponteiros.
        tmp_txaddress_pa = 
            (unsigned long) __E1000AllocCont ( 
                 E1000_DEFAULT_BUFFER_SIZE, 
                 (unsigned long *) &d->tx_buffers_virt[i] );
        
        if (tmp_txaddress_pa == 0){
            panic("__initialize_tx_support: tmp_txaddress_pa\n");
        }

        // Buffer (PA)
        // Physical pointer for the buffer.
        // Two parts of 32bit each.
        // d->tx_buffers_virt[i] is for the VA.

        d->legacy_tx_descs[i].addr_lsb = (unsigned int) tmp_txaddress_pa;  // LSB
        d->legacy_tx_descs[i].addr_msb = (unsigned int) (tmp_txaddress_pa >> 32);  // MSB
        if (d->legacy_tx_descs[i].addr_lsb == 0)
        {
            panic ("__initialize_tx_support: d->legacy_tx_descs[i].addr_lsb\n");
        }

        // Setup the buffer lenght
        d->legacy_tx_descs[i].length = (uint16_t) E1000_DEFAULT_BUFFER_SIZE;

        //cmd: bits
        //IDE VLE DEXT RSV RS IC IFCS EOP
        //IDE  (bit 7) - Interrupt Delay Enable
        //VLE  (bit 6) - VLAN Packet Enable
        //DEXT (bit 5) - Descriptor extension (#importante: '0' for legacy mode)
        //RSV  (bit 4) - Reserved
        //RS   (bit 3) - Report status
        //IC   (bit 2) - Insert checksum
        //IFCS (bit 1) - Insert FCS (CRC)
        //EOP  (bit 0) - End of packet

        d->legacy_tx_descs[i].cmd = 0;
        // ?
        // #define TSTA_DD  (1 << 0)    // Descriptor Done
        d->legacy_tx_descs[i].status = 1;
    };

    d->tx_cur = 0;  // Current index

//========================================
// ## TX ##
//transmit
//Setup the (transmit) ring registers.
// Pass the physical address (and some other informations) 
// of the transmit buffer
//TDBAL	= 0x3800,	/* Tx Descriptor Base Address Low */
//TDBAH	= 0x3804,	/* Tx Descriptor Base Address High */

// low address. (Ring's address)
    __E1000WriteCommand (
        d, 
        0x3800, 
        (unsigned int) d->tx_descs_phys );
// high address
    __E1000WriteCommand (
        d, 
        0x3804, 
        (unsigned int) (d->tx_descs_phys >> 32) );

/*
// #debug
    printk ("PA_LOW={%x} PA_HIGH={%x} VA={%x} \n",
        d->tx_descs_phys,
        (d->tx_descs_phys >> 32), 
        d->legacy_tx_descs );
    while(1){}
*/

// =================
// Lenght for all TX descriptors: (8*16) = 128
    size_t LenTX = (E1000_NUM_TX_DESC*16);
    __E1000WriteCommand (d, 0x3808, LenTX);

// =================

// Head and tail indexes for tx
    __E1000WriteCommand (d, 0x3810, E1000_TX_HEAD);
    __E1000WriteCommand (d, 0x3818, E1000_TX_TAIL);

	//#define E1000_TCTL     0x00400  /* TX Control - RW */
    //• CT = 0x0F (16d collision)
    //• COLD: HDX = 511 (0x1FF); FDX = 63 (0x03F)
    //• PSP = 1b
    //• EN=1b
    //• All other fields 0b	
     /* Transmit Control */
    //#define E1000_TCTL_RST    0x00000001    /* software reset */
    //#define E1000_TCTL_EN     0x00000002    /* enable tx */
    //#define E1000_TCTL_BCE    0x00000004    /* busy check enable */
    //#define E1000_TCTL_PSP    0x00000008    /* pad short packets */
    //#define E1000_TCTL_CT     0x00000ff0    /* collision threshold */
    //#define E1000_TCTL_COLD   0x003ff000    /* collision distance */
    //#define E1000_TCTL_SWXOFF 0x00400000    /* SW Xoff transmission */
    //#define E1000_TCTL_PBE    0x00800000    /* Packet Burst Enable */
    //#define E1000_TCTL_RTLC   0x01000000    /* Re-transmit on late collision */
    //#define E1000_TCTL_NRTU   0x02000000    /* No Re-transmit on underrun */
    //#define E1000_TCTL_MULR   0x10000000    /* Multiple request support */

	//habilita esses dois campos e o resto é zero.
    //• GRAN = 1b (descriptors)
    //• WTHRESH = 1b
    //• All other fields 0b.	
	//#define E1000_TXDCTL_WTHRESH 0x003F0000 /* TXDCTL Writeback Threshold */
	//#define E1000_TXDCTL_GRAN    0x01000000 /* TXDCTL Granularity */
	//#define E1000_TXDCTL   0x03828  /* TX Descriptor Control - RW */

    __E1000WriteCommand (
        d, 
        0x3828, 
        (0x01000000 | 0x003F0000) 
    );

/*
// 0x400
    __E1000WriteCommand ( 
        d, 
        0x400, 
        ( 0x00000ff0 | 0x003ff000 | 0x00000008 | 0x00000002) );
	//E1000WriteCommand(d, 0x400, 0x10400FA);  //TCTL	= 0x0400,	//Transmit Control 
	//E1000WriteCommand(d, 0x400, 0x3003F0FA);
	//E1000WriteCommand(d, 0x400, (1 << 1) | (1 << 3) );
*/

/*
#define TCTL_EN          (1 << 1)    // Transmit Enable
#define TCTL_PSP         (1 << 3)    // Pad Short Packets
#define TCTL_CT_SHIFT    4           // Collision Threshold
#define TCTL_COLD_SHIFT  12          // Collision Distance
#define TCTL_SWXOFF      (1 << 22)   // Software XOFF Transmission
#define TCTL_RTLC        (1 << 24)   // Re-transmit on Late Collision
*/

/*
    __E1000WriteCommand(
        d, 
        0x400,  
        TCTL_EN
        | TCTL_PSP
        | (15 << TCTL_CT_SHIFT)
        | (64 << TCTL_COLD_SHIFT)
        | TCTL_RTLC);
*/

// Transmit Control Register
// bits  1010b
    //uint32_t val = (uint32_t) __E1000ReadCommand (d, 0x400);
    //__E1000WriteCommand (d, 0x400, val | TCTL_EN | TCTL_PSP );
    //__E1000WriteCommand (d, 0x400, val | 0x2 );

    __E1000WriteCommand (
        d, 
        0x400, 
        (0x00000ff0 | 0x003ff000 | 0x00000008 | 0x00000002) 
    );

//=====================

// 0x410
// IPGT = 8
// IPGR1 = 2
// IPGR2 = 10
    //#define E1000_TIPG     0x00410  /* TX Inter-packet gap -RW */	

/*
    __E1000WriteCommand ( 
        d,
        0x410,
        (  0x0000000A | 0x00000008 | 0x00000002) ); 
*/

    __E1000WriteCommand (
        d, 
        0x410, 
        0x0060200A 
    );

// Talvez ja fizemos isso. 
// Initialize the transmit descriptor registers (TDBAL, TDBAH, TDL, TDH, and TDT).

    //eth_write(base_addr, REG_ADDR_MAC_CONF,
	//	  /* Set the RMII speed to 100Mbps */
	//	  MAC_CONF_14_RMII_100M |
	//	  /* Enable full-duplex mode */
	//	  MAC_CONF_11_DUPLEX |
	//	  /* Enable transmitter */
	//	  MAC_CONF_3_TX_EN |
	//	  /* Enable receiver */
	//	  MAC_CONF_2_RX_EN);	   
	
	//iow32(d, TCTL, TCTL_EN);

	//printk("__initialize_tx_support: Done\n");
	
	//endereço físico  dos rings;
	//printk("tx_ring_pa=%x rx_ring_pa=%x \n", 
	//    d->rx_descs_phys, d->tx_descs_phys );
}

// 00100h - Receive Control Register
static void __initialize_rx_support(struct intel_nic_info_d *d)
{
    register int i=0;

    if ((void*) d == NULL){
        panic("__initialize_rx_support: d\n");
    }

// And alloc the phys/virt address of the receive buffer.

    uint32_t size_all_rx_desc = 
        (uint32_t) ((sizeof(struct legacy_rx_desc) * 32) +16);

// VA in d->legacy_rx_descs.
// PA in d->rx_descs_phys.
    d->rx_descs_phys = 
        __E1000AllocCont (
            size_all_rx_desc, 
            (unsigned long *)(&d->legacy_rx_descs) );

    if (d->rx_descs_phys == 0){
        panic ("__initialize_rx_support: d->rx_descs_phys\n");
    }

// rx
// tmp physical address.
    unsigned long tmp_rxaddress_pa=0;

    for ( i=0; i<E1000_NUM_RX_DESC; i++ )
    {
        // Alloc the phys/virt address of this transmit desc
        // IN:  size, return virtual address.
        // OUT: physical address
        // vamos alocar memória e retornar o endereço físico.
        // 32 buffers para recebimento.
        // O endereço virtual fica salvo no array de ponteiros.
        tmp_rxaddress_pa = 
            (unsigned long) __E1000AllocCont ( 
                E1000_DEFAULT_BUFFER_SIZE, 
                (unsigned long *) &d->rx_buffers_virt[i] );

        if (tmp_rxaddress_pa == 0){
            panic("__initialize_rx_support: tmp_rxaddress_pa\n");
        }

        // Buffer (PA)
        // Physical address for the buffer.
        // The address has two 32 bit parts.
        // d->rx_buffers_virt[i] is for a 64bit VA.

        d->legacy_rx_descs[i].addr_lsb = (unsigned int) tmp_rxaddress_pa;
        d->legacy_rx_descs[i].addr_msb = (unsigned int) (tmp_rxaddress_pa >> 32);
        if (d->legacy_rx_descs[i].addr_lsb == 0)
        {
            panic ("__initialize_rx_support: d->legacy_rx_descs[i].addr_lsb\n");
        }

        // Setup the buffer lenght
        d->legacy_rx_descs[i].length = (uint16_t) E1000_DEFAULT_BUFFER_SIZE;
        d->legacy_rx_descs[i].status = 0;
    };

    d->rx_cur = 0;  // Current index

// ===================================
// ## RX ##
// receive
// Setup the (receive) ring registers.
// Pass the physical address (and some other informations) of the receive buffer

// Low address
    __E1000WriteCommand (
        d, 
        0x2800, 
        (unsigned int) d->rx_descs_phys );
// High address
    __E1000WriteCommand (
        d, 
        0x2804, 
        (unsigned int) (d->rx_descs_phys >> 32) );

/*
// #debug
    printk ("PA_LOW={%x} PA_HIGH={%x} VA={%x} \n",
        d->rx_descs_phys,
        (d->rx_descs_phys >> 32), 
        d->legacy_rx_descs );
    while(1){}
*/

// Lenght for all RX descriptors: (32*16) = 512
    size_t LenRX = (E1000_NUM_RX_DESC*16);
    __E1000WriteCommand (d, 0x2808, LenRX);

// Set head and tail indexes for rx
    __E1000WriteCommand (d, 0x2810, E1000_RX_HEAD);
    __E1000WriteCommand (d, 0x2818, E1000_RX_TAIL);

// receive control
// RCTL = 0x0100, /* Receive Control */
    __E1000WriteCommand (d, 0x100, 0x602801E);

// RX Delay Timer Register
    //__E1000WriteCommand (d, 0x2820, 0);
}

// Reset the controller
// + Step1: Reset
// + Step2: Initialization
static int __e1000_reset_controller(struct intel_nic_info_d *d)
{
    uint32_t ctrl;
    register int i=0;

    // #debug
    //printk("__e1000_reset_controller:\n");

    if ((void*) d == NULL){
        panic("__e1000_reset_controller: d\n");
    }
    //if (d->magic != 1234)
        //panic("__e1000_reset_controller: d validation\n");
        
// base address
// 0x0 is an invalid base address.
    if (d->registers_base_address == 0){
        panic ("__e1000_reset_controller: d->registers_base_address\n");
    }

// ========================================================
// Reset

// #bugbug
// The routine that resets the controller 
// via REG_CTRL actually broke the device driver on Virtualbox.
// Do not use it this way.

// ========================================================
// Initialize

// If in the future we want to enable flow control, we’d set:
// FCAL/FCAH to the standard pause MAC (01:80:C2:00:00:01),
// FCT to 0x8808,
// FCTTV to a non‑zero pause time (e.g. 0xFFFF).

// Clear the Multicast Table Array (MTA)
    for (i=0; i<128; i++){
        __E1000WriteCommand ( d, 0x5200 + (i * 4), 0 );
    };

    __initialize_tx_support(d);
    __initialize_rx_support(d);

    __e1000_linkup(d);
    __e1000_enable_interrupt(d);

    return 0;
}

//=======================================================
// #ps:
// Here we are setting up IRQ in the context of legacy PIC.
// This implementation is fragile and messy.
//
// __e1000_setup_irq:
//     Setup nic irq 
// #importante
// Isso é usado por uma hotina em headlib.s para 
// configurar uma nova entrada na idt. 
// Essa função é chamada pelo driver de PCI quando encontrar
// o dispositivo Intel apropriado.
// #bugbug
// Called by pciHandleDevice.

// O assembly tem que pegar aqui.
uint8_t nic_idt_entry_new_number=0;
//na verdade o assembly esta usando outro endereço
//uint32_t nic_idt_entry_new_address;
unsigned long nic_idt_entry_new_address=0; //global

static void __e1000_setup_irq(int irq_line)
{
    //debug_print ("__e1000_setup_irq: [FIXME]\n");

// irq line.
    uint8_t irq = (uint8_t) (irq_line & 0xFF);
// handler address.
// #bugbug: 
// Na verdade o assembly esta usando outro endereço.
// #todo: 64bit.
    unsigned long handler = (unsigned long) &irq_E1000; 
// #importante
// Transformando irq em número de interrupção.
// 9+32=41.
    uint8_t idt_num = (uint8_t) (irq + 32);

//#debug OK (irq=9) 
//#debug interrupção=41
    printk("__e1000_setup_irq: irq={%d} idt_num={%d} handler={%x}\n", 
        irq, idt_num, handler );
	//printk ("PCIRegisterIRQHandler: pin={%d}\n",
        // currentNIC->pci->irq_pin);  //shared INTA#

	//while(1){} 

//
// Creating IDT entry
//

// Chamando asm:
// número e endereço.
// #obs: Essas variáveis são declaradas nesse arquivo
// o assembly terá que pegar.
// Essa é a rotina em assembly que cria uma entrada na idt para 
// o nic, com base nas variáveis que são importadas pelo assembly.
// headlib.asm
// deveria ir para hwlib.asm

    nic_idt_entry_new_number = 
        (unsigned long) (idt_num & 0xFF);

//not used for now.
//na verdade o assembly esta usando outro endereço
    nic_idt_entry_new_address = (unsigned long) handler; 

    printk("__e1000_setup_irq: interrupt={%d} handler={%x}\n", 
        nic_idt_entry_new_number, nic_idt_entry_new_address );

// Call assembly.
// #todo: Move this export to the top of this document.
    extern void asm_nic_create_new_idt_entry(void);
    asm_nic_create_new_idt_entry();
}

static int 
__mapping_nic1_device_address(
    unsigned long pa,
    unsigned long va)
{
// OUT: 0=ok | -1=fail
// see: paging.c
    return (int) mm_map_2mb_region_in_pd0(pa, va);
}

// Action after the transmission event
// Updates counters when TX completes.
// We receive an interrupt telling us that
// the transmission is completed. So, here we simply
// update the counters.
static void __e1000_on_transmit(void)
{
    // printk ("__e1000_on_transmit: Transmit completed\n");
    e1000_tx_counter++;
    networkUpdateCounter(1);
}

// #ps:
// This is an old and well tested implementation.
// But the loop hangs when testing it on qemu. Not in Virtualbox.
// e1000hw_send:
// Send a packet using the Intel e1000 NIC.
// Prepares a transmit descriptor, copies the data into the NIC buffer,
// and updates the hardware registers to trigger transmission.

/*
int 
e1000hw_send(
    struct intel_nic_info_d *dev, 
    size_t len, 
    const char *data )
{
    // #ps: Structure only for Intel NIC device
    struct intel_nic_info_d *target_dev;
    uint16_t old=0;

// Validate device pointer
    if ((void*) dev == NULL){
        printk("e1000hw_send: dev\n");
        goto fail;
    }
    if (dev->magic != 1234){
        printk("e1000hw_send: dev validation\n");
        goto fail;
    }
    target_dev = (struct intel_nic_info_d *) dev;

    // Time in ticks
    gE1000OutputTime = (unsigned long) get_ticks();
    target_dev->output_time = gE1000OutputTime;

    // Validate packet length
    if (len <= 0)
        panic("e1000hw_send: len=0\n");
    // #test
    // 8192 
    if (len > E1000_DEFAULT_BUFFER_SIZE)
        panic("e1000hw_send: len\n");

    if ((void*) data == NULL){
        panic("e1000:_send: data\n");
    }


// #todo: This is a work in progress!
// Let do not send if the adapter is busy.
//    if (target_dev->busy == TRUE) {
//        printk("e1000hw_send: Adapter busy, try later\n");
//        return -EBUSY;
//    }

    target_dev->busy = TRUE;

// Check link state before sending
// #todo
// This is a work in progress
    if (target_dev->link_state == 0) 
    {
        printk("e1000hw_send: Link is DOWN, cannot send\n");
        printk("e1000hw_send: [debug] Force link up\n");
        __e1000_handle_link_up(target_dev);
        //return -EIO;  // or -1
    }

// Current descriptor index
    old = target_dev->tx_cur;
    if (old >= E1000_NUM_TX_DESC){
        panic("e1000hw_send: [send] old\n");
    }

// Copy packet data into NIC’s transmit buffer (VA)
// IN: Buffer, data, len
    memcpy(
        (void *) target_dev->tx_buffers_virt[old],  // NIC buffer (virtual address)
        (const void *) data,  // Application buffer
        (size_t) len );

// Fill in descriptor fields:
// lenght:  What is the correct size when sending?
// cmd:     CMD_EOP | CMD_IFCS | CMD_RS;
// status:  Clear status (not done yet)

    target_dev->legacy_tx_descs[old].length = (uint16_t) len;
    target_dev->legacy_tx_descs[old].cmd    = (uint8_t) 0x1B;    
    target_dev->legacy_tx_descs[old].status = (uint8_t) 0;

// Advance tx_cur (circular buffer)
// It says who will be the next descriptor to use for transmission.
    target_dev->tx_cur = (uint16_t) ((target_dev->tx_cur + 1) % 8);

// Updates hardware register: 
// Write tail pointer register (TDT) to notify hardware.
// Writes to the Transmit Descriptor Tail (TDT) register 
// at offset 0x3818. This tells the NIC there’s a new packet ready.

    __E1000WriteCommand( target_dev, 0x3818, target_dev->tx_cur );

// Wait until hardware sets "Descriptor Done" in status.
// Wait on the old descriptor, which is the one we just filled and sent.

    printk("e1000hw_send: loop\n");

// #bugbug
// The polling loop isn't volatile (likely culprit)
    while (1){
        if ( (target_dev->legacy_tx_descs[old].status & 0xFF) != 0 ) 
        {
            break;  // TX complete
        }
        // Optionally: add a small pause or yield here
    };

    printk("e1000hw_send: loop done\n");

    target_dev->busy = FALSE;
    return 0;

fail:
    if ((void*) target_dev != NULL)
    {
        if (target_dev->magic == 1234)
            target_dev->busy = FALSE;
    }
    return (int) -1;
}
*/

// #test 
// New implementation considering a volative structure pointer
// e1000hw_send:
// Send a packet using the Intel e1000 NIC.
// Returns 0 on success, -1 on failure.
int 
e1000hw_send(
    struct intel_nic_info_d *dev, 
    size_t len, 
    const char *data )
{
    struct intel_nic_info_d *target_dev = NULL;   // initialized for the fail path
    volatile struct legacy_tx_desc *desc;         // volatile: the NIC writes to it via DMA
    uint16_t old = 0;
    unsigned long spin = 0;

// Validate device pointer
    if ((void*) dev == NULL){
        printk("e1000hw_send: dev\n");
        goto fail;
    }
    if (dev->magic != 1234){
        printk("e1000hw_send: dev validation\n");
        goto fail;
    }
    target_dev = dev;

// Validate packet
    if (len == 0 || len > E1000_DEFAULT_BUFFER_SIZE){
        printk("e1000hw_send: invalid len=%d\n", (int) len);
        goto fail;
    }
    if ((void*) data == NULL){
        printk("e1000hw_send: data\n");
        goto fail;
    }

// Time in ticks
    gE1000OutputTime = (unsigned long) get_ticks();
    target_dev->output_time = gE1000OutputTime;

    target_dev->busy = TRUE;

// Check the REAL link state (STATUS.LU), not a faked one.
// If it's down, request link up once and check again.
    __e1000_detect_link_info(target_dev);
    if (target_dev->link_state == 0)
    {
        printk("e1000hw_send: link down (STATUS=%x), trying SLU\n",
            __E1000ReadCommand(target_dev, REG_STATUS));

        __e1000_linkup(target_dev);
        __e1000_detect_link_info(target_dev);

        if (target_dev->link_state == 0){
            printk("e1000hw_send: link still down, aborting\n");
            goto fail;
        }
    }

// Current descriptor index
    old = target_dev->tx_cur;
    if (old >= E1000_NUM_TX_DESC){
        printk("e1000hw_send: old\n");
        goto fail;
    }

// #ps: Volatile

    desc = (volatile struct legacy_tx_desc *) &target_dev->legacy_tx_descs[old];

// Copy packet data into the NIC's transmit buffer (VA)
    memcpy(
        (void *) target_dev->tx_buffers_virt[old],
        (const void *) data,
        (size_t) len );

// Fill in the descriptor.
// cmd = EOP (0x01) | IFCS (0x02) | RS (0x08) = 0x0B
// status = 0 (clear DD, so we can wait for the NIC to set it)
    desc->length = (uint16_t) len;
    desc->cmd    = (uint8_t) 0x0B;
    desc->status = (uint8_t) 0;

// Make sure the buffer and the descriptor are fully written
// before we tell the NIC about them.
    asm volatile ("mfence" ::: "memory");

// Advance tx_cur (circular)
    target_dev->tx_cur = (uint16_t) ((old + 1) % E1000_NUM_TX_DESC);

// Write TDT: tells the NIC there's a new packet ready.
    __E1000WriteCommand(target_dev, 0x3818, target_dev->tx_cur);

// Wait for the DD (Descriptor Done) bit, bit 0 of status.
// Reading through the volatile pointer forces a fresh load every iteration.
    spin = 1000000;
    while ((desc->status & 0x01) == 0)
    {
        if (--spin == 0)
        {
            // Fail
            printk("e1000hw_send: TIMEOUT idx=%d TDH=%d TDT=%d STATUS=%x TCTL=%x\n",
                old,
                __E1000ReadCommand(target_dev, 0x3810),   // TDH
                __E1000ReadCommand(target_dev, 0x3818),   // TDT
                __E1000ReadCommand(target_dev, REG_STATUS),
                __E1000ReadCommand(target_dev, 0x400));   // TCTL
            goto fail;
        }
        asm volatile ("pause" ::: "memory");
    }

    target_dev->busy = FALSE;
    return 0;

fail:
    if ((void*) target_dev != NULL)
    {
        if (target_dev->magic == 1234)
            target_dev->busy = FALSE;
    }
    return (int) -1;
}


// Action after the receiving event
// Drains RX descriptors, fetches frames, and 
// hands them to the network stack.
// Frame size?
// + The standard Ethernet (IEEE 802.3) frame size is 1,518 bytes.
// + Ethernet header (14 bytes).
// + The payload (IP packet, usually 1,500 bytes).
// + Frame Check Sequence (FCS) field (4 bytes).
static void __e1000_on_receive(void)
{
    // Frame support
    unsigned char *frame;
    uint16_t frame_lenght = 0x0000;
    uint16_t old=0;  // Descriptor index

// The current NIC.
// (Intel structure?)
// #bugbug:
// We still don't have a pointer for the current device.
// and this structure represents only an Intel device.

    if ((void*) currentNIC == NULL){
        return;
    }
    if (currentNIC->magic != 1234){
        return;
    }

// #todo
// Explain it better.

    //while ( ( currentNIC->legacy_rx_descs[ currentNIC->rx_cur ].status & 0x01) == 0x01 ) 
    while (1)
    {
        // #test
        if (( currentNIC->legacy_rx_descs[ currentNIC->rx_cur ].status & 0x01) != 0x01)
            break;

        // Pega o atual e circula.
        old = currentNIC->rx_cur;
        if (old >= E1000_NUM_RX_DESC){
            panic("__e1000_on_receive: [receive] old\n");
        }
        currentNIC->rx_cur = (currentNIC->rx_cur + 1) % E1000_NUM_RX_DESC; 

        //printk ("BUFFER ID: gotten from %d\n", old);

        // Get the frame base address.
        // frame addres and frame lenght.
        frame = (unsigned char *) currentNIC->rx_buffers_virt[old];
        frame_lenght = (uint16_t) currentNIC->legacy_rx_descs[old].length;

        // Validation
        if ((void*) frame == NULL){
            panic ("__e1000_on_receive: frame\n");
        }
        if (frame_lenght > E1000_DEFAULT_BUFFER_SIZE){
            panic ("__e1000_on_receive: frame_lenght\n");
        }

        // Somente apagar o primeiro bit
        currentNIC->legacy_rx_descs[old].status &= ~1;

        // ?? Provavelmente seleciona o buffer antes de circular.
        // #bugbug: devemos circular primeiro pra depois chamar essa rotina?
        // RDT - Receive Descriptor Tail
        // REG_RXDESCTAIL
        __E1000WriteCommand ( currentNIC, 0x2818, old );

        //#test buffer
        //eh = (void*) buffer;
        // IN:
        // + frame address
        // + frame lenght
        // see: network.c
        if ((void*) frame != NULL)
        {
            network_on_receiving ( 
                (const unsigned char*) frame, 
                (ssize_t) (frame_lenght & 0xFFFF) );

            e1000_rx_counter++;
            networkUpdateCounter(2);
        }
    };
}

// What 0x10 (RXDMT0) Actually Means
//
// + Low Descriptor Warning. The NIC triggers this interrupt when 
//   the number of free, ready-to-use Receive Descriptors (RDs) remaining 
//   in the hardware ring buffer drops below a configured 
//   minimum threshold (set via the RCTL.RDMTS bits).
//
// + Ring Starvation Prevention. It acts as an early warning to your 
//   device driver that the hardware is running out of empty buffers 
//   to place incoming Ethernet frames into.
//
// + Driver Action. When your interrupt handler sees status & 0x10, 
//   your driver should process received packets, replenish the 
//   receive descriptor ring with fresh buffers, and update the 
//   Receive Descriptor Tail (RDT) register so the NIC 
//   does not drop incoming packets.
// 0x10 - Still good threshold
// Receive at minimum
// INTERRUPT_RXDMT0
// RXDMT0 (Receive Descriptor Minimum Threshold hit)

static void __e1000_on_receive_is_at_minimum(void)
{
    // At minimum means, it is still good for receiving.
    // #todo: Maybe we need to set this state into the structure
}

// TXD_LOW
// Bit 15 (0x8000) corresponds to TXD_LOW (Transmit Descriptor Low).
// The NIC has finished sending almost all queued packets and 
// the transmit ring is nearly empty.

static void __e1000_on_transmit_is_low(void)
{
    // Low means, we have good space to transmit.
    // #todo: Maybe we need to set this state into the structure
}


// __e1000hw_IRQ_imp:
// Interrupt handler
// Procedure called by the DeviceInterface_e1000() 
// + Reads the ICR (Interrupt Cause Register) at offset 0xC0.
// 

static int
__e1000hw_IRQ_imp(
    struct intel_nic_info_d *dev )
{
    struct intel_nic_info_d *target_dev;

// Interrupt cause register (ICR) at offset 0xC0
    uint32_t InterruptCause=0;
    int fTXDW = FALSE;
    int fTXQE = FALSE;
    int fLSC  = FALSE;
    int fRXT0 = FALSE;
    int fTXD_LOW = FALSE;
    int fRXDMT0 = FALSE;

// Validate pointer
    if ((void*) dev == NULL)
        panic("__e1000hw_IRQ_imp: dev\n");
    if (dev->magic != 1234){
        panic("__e1000hw_IRQ_imp: dev validation\n");
    }
    target_dev = dev;

    target_dev->busy = TRUE;


// #bugbug:
// We're doing this before reading ICR. That is not good.

// Writing 1 to IMS (0xD0) at the top of the ISR does two unintended things:
// + Unnecessary MMIO write: IMS is a set-only mask 
//   register (1 enables bit 0 TXDW, 0 leaves other bits unchanged). 
//   It does not need to be written inside the ISR—only once during device initialization.
// + Race window: Modifying IMS right before reading ICR can 
//   trigger an immediate spurious interrupt cycle on some 
//   emulated controllers (like QEMU). 
//
// #fix: (We are still testing it)
// Remove this line from the ISR and set your full mask once in your init routine.

// 0xD0 - IMS - Interrupt Mask Set/Read register.
// Without this, the card may spam interrupts.
// bit 0 - TXDW - Sets mask for Transmit Descriptor Written Back.

    // __E1000WriteCommand(target_dev, REG_INTERRUPT_MASK_SET, 1);


//
// Read and clear 0xC0
//

// Status
// ICR - Interrupt Cause Read register
// #important: This is really necessary. 
// Without this the controller can stop generating interrupts.

    InterruptCause = (uint32_t) __E1000ReadCommand(target_dev, 0xC0);

// Status
// 0xC0 - Interrupt Cause Read Register
    //__E1000WriteCommand( target_dev, 0xC0, InterruptCause );

// Clear all the bits.
// We’ve already acknowledged by reading, but 
// explicitly clearing ensures no stale bits remain.
// #ps: 
// Double clearing: 
// On Intel docs, reading ICR is usually enough to clear it. 
// Writing 0xffffffff is not strictly required, and 
// in some emulators (like VirtualBox) it can behave oddly. 
// On the e1000, failing to clear ICR is one 
// of the most common reasons for “interrupt starvation,” 
// especially in emulators like VirtualBox.

    // __E1000WriteCommand( target_dev, 0xC0, 0xffffffff );

//
// Check the interrupt cause in ICR.
//

/*
0x01: TXDW
Transmit Descriptor Written Back: 
Hardware completed packet transmission.

0x02: TXQE
Transmit Queue Empty: 
No descriptors left in the transmit ring.

0x04: LSC
Link Status Change: 
Network cable connected/disconnected or speed altered.

0x08: RXSEQ
Receive Sequence Error: 
Ethernet frame sequencing error detected.

0x10: RXDMT0
Receive Descriptor Minimum Threshold: 
Free space in the receive queue is critically low.

0x20: 
Not used on 82540/82543, leave as “reserved.”

0x40: RXO
Receiver Overrun: 
Hardware FIFO filled up; incoming data is dropped.

0x80: RXT0
Receiver Timer Interrupt: 
Packets received and the hardware throttling timer expired.

0x100: Reserved — not used.
0x200: MDAC (0x200) — MDIO/EEPROM access complete.
0x400: RXCFG (0x400) — RX configuration event.
0x800:  EN0 (0x0800) → General Purpose Interrupt 0 (PHYINT)

0x1000: EN1 (0x1000) → General Purpose Interrupt 1
0x2000: EN2 (0x2000) → General Purpose Interrupt 2
0x4000: EN3 (0x4000) → General Purpose Interrupt 3
0x8000: TXD_LOW
The transmit descriptor count has fallen below a configured low threshold

0x10000: SRPD
Small Receive Packet Detect Interrupt
The receive descriptor count has fallen below a configured low threshold

*/

// About this new logic:
// Logically it fits the old style ... 
// but now, inside the if statements we can check 
// more than one flag if we want.

//
// == Detection phase ====
//


    if (InterruptCause == 0){
        goto fail;
    }

    // 0x01 - Transmit completed
    // INTERRUPT_TXDW
    if (InterruptCause & 0x01){
        fTXDW = TRUE;
    } 

    // 0x02
    // INTERRUPT_TXQE
    if (InterruptCause & 0x02){
        fTXQE = TRUE;
    } 

    // 0x04 - Linkup
    // INTERRUPT_LSC
    // Start link.
    // Bit 2 (LSC – Link Status Change) is the one that 
    // fires when the cable is plugged/unplugged.
    // When the NIC detects a change (carrier lost or gained), 
    // it raises an interrupt. This handler sees bit 0x04 set, 
    // logs “Start link,” and calls __e1000_linkup().
    if (InterruptCause & 0x04){
        fLSC = TRUE;
    } 

    // 0x80 - Packege received
    // INTERRUPT_RXT0
    if (InterruptCause & 0x80){
        fRXT0 = TRUE;
    } 


// What 0x10 (RXDMT0) Actually Means
//
// + Low Descriptor Warning. The NIC triggers this interrupt when 
//   the number of free, ready-to-use Receive Descriptors (RDs) remaining 
//   in the hardware ring buffer drops below a configured 
//   minimum threshold (set via the RCTL.RDMTS bits).
//
// + Ring Starvation Prevention. It acts as an early warning to your 
//   device driver that the hardware is running out of empty buffers 
//   to place incoming Ethernet frames into.
//
// + Driver Action. When your interrupt handler sees status & 0x10, 
//   your driver should process received packets, replenish the 
//   receive descriptor ring with fresh buffers, and update the 
//   Receive Descriptor Tail (RDT) register so the NIC 
//   does not drop incoming packets.

    // 0x10 - Still good threshold
    // Receive at minimum
    // INTERRUPT_RXDMT0
    // RXDMT0 (Receive Descriptor Minimum Threshold hit)
    if (InterruptCause & 0x10){
        fRXDMT0 = TRUE;
    } 

    // TXD_LOW
    // Bit 15 (0x8000) corresponds to TXD_LOW (Transmit Descriptor Low).
    // The NIC has finished sending almost all queued packets and 
    // the transmit ring is nearly empty.
    if (InterruptCause & 0x8000){
        fTXD_LOW = TRUE;
    } 


//
// == Dispatch phase ====
//


// #bugbug:
// Using goto done; for all the cases is wrong.
// The bug: The e1000 frequently sets multiple bits in ICR 
// at the exact same time. 
// #test: (Not teste yet)
// The fix: 
// Remove goto done; from every if block so all set flags 
// are serviced in a single ISR pass.

// ---------------------------
    if (fTXDW == TRUE){
        __e1000_on_transmit();
        // goto done;
   }

// ---------------------------
    if (fTXQE == TRUE){
        printk("__e1000hw_IRQ_imp: Transmit queue empty\n");
        // goto done;
    }

// ---------------------------
// 0x04 - Linkup
// INTERRUPT_LSC
// Start link.
// Bit 2 (LSC – Link Status Change) is the one that 
// fires when the cable is plugged/unplugged.
// When the NIC detects a change (carrier lost or gained), 
// it raises an interrupt. This handler sees bit 0x04 set, 
// logs “Start link,” and calls __e1000_linkup().

    if (fLSC == TRUE)
    {
        printk("__e1000hw_IRQ_imp: Link status change\n");

        // Get link state
        __e1000_detect_link_info(target_dev);

        // If PHY says “up”,  we set SLU.
        // If PHY says “down”, we clear SLU.
        // + If STATUS says link is up: 
        //   We force link up again by setting SLU.
        // + If STATUS says link is down:
        //   We force link down by clearing SLU.
        // It’s a bit redundant, but it keeps 
        // the driver’s internal state (link_state) 
        // synchronized with the hardware.

        if (target_dev->link_state == 1) {
            __e1000_handle_link_up(target_dev);
        } else {

            printk("e1000: Link is Down\n");
            __e1000_handle_link_down(target_dev);

            // #ps: Brute force for now
            printk("e1000: Force link up (bugbug)\n");
            __e1000_linkup(target_dev);
        }

        // goto done;
    }

// --------------------------------
    if (fRXT0 == TRUE){
        __e1000_on_receive();
        // goto done;
    }

// ---------------------------
    if (fRXDMT0 == TRUE){
        // printk("__e1000hw_IRQ_imp: low threshold\n");
        __e1000_on_receive_is_at_minimum();
        // goto done;
    }

// ---------------------------
    if (fTXD_LOW == TRUE){
        __e1000_on_transmit_is_low();
        // printk ("__e1000hw_IRQ_imp: status = 0x8000\n");
        // goto done;
    }


done:

    target_dev->busy = FALSE;
    return 0;

fail:
    if ((void*) target_dev != NULL)
    {
        if (target_dev->magic == 1234)
            target_dev->busy = FALSE;
    }
    return (int) -1;
}

// Interrupt handler
// #todo: Implement the return value.
static int DeviceInterface_e1000(void)
{
    struct intel_nic_info_d *target_dev;  // Local
    int rv = -1;

    // Time in ticks
    gE1000InputTime = (unsigned long) get_ticks();

// The current NIC.
// (Intel structure?)
// #bugbug:
// We still don't have a pointer for the current device.
// and this structure represents only an Intel device.

    target_dev = currentNIC;

    if ((void*) target_dev == NULL)
        goto fail;
    if (target_dev->magic != 1234)
        goto fail;
    target_dev->input_time = (unsigned long) gE1000InputTime;

    rv = (int) __e1000hw_IRQ_imp(target_dev);

    // #todo
    // Maybe we can handle the rv here.

    return (int) rv;

fail:
    return (int) -1;
}

/*
 * irq_E1000:
 *     Esse é o handler da interrupção para o NIC intel 8086:100E.
 *     Esse é o driver do controlador, ele não atua sobre protocolos 
 * de rede, então deve-se enviar uma mensagem para o servidor de rede 
 * para ele analizar o conteúdo do buffer, para assim decidir qual 
 * é o protocolo e redirecionar para a rotina de tratamento do 
 * protocolo específico.
 *     Esse é o driver do controlador, ele deve solicitar ao kernel
 * qual é o PID do processo que é o servidor de rede, e enviar
 * a mensagem para ele, contendo o endereço do buffer.
 */
// Isso é chamado pelo assembly.

// >> The interrupt handler
__VOID_IRQ 
irq_E1000(void)
{
    // Is the driver initialized?
    if (e1000_initialized != TRUE){
        goto ExitIRQ;
    }

    // Call the handler
    int Status = DeviceInterface_e1000();
    if (Status < 0){
        // 
    }

ExitIRQ:

    // apic eoi

    if (CONFIG_NO_SMP != 1)
        local_apic_eoi(0);  // BSP
}


//
// $
// INITIALIZATION
//

// ---------------------------------------------
// DDINIT_e1000:
// Called by ...
// Initialize the driver.
// == NIC Intel. ===================
// #bugbug
// Ver em que hora que os buffers são configurados.
// precisam ser os mesmos encontrados na 
// infraestrutura de network e usados pelos aplicativos.
// #todo
// O driver funciona na virtualbox,
// se optarmos por PIIX3. Em ICH9 não funciona.
// Estamos suspendendo porque as interrupçoes
// geram muito ruido e a inicialização nem consegue
// terminar. Talvez tenha algo a ver com habilitar
// as interrupções antes do momento em que o
// init habilita as interrupções.

/*
Important distinction:
PHY setup: 
The PHY (physical layer) handles auto‑negotiation, speed, duplex, and 
carrier detection. The code doesn’t directly program PHY registers here, 
it relies on the MAC’s link control bits and the PHY’s default negotiation.

MAC setup: 
The code is programming the MAC 
(controller registers, descriptor rings, control logic).
*/

// Steps:
// So what is DDINIT_e1000 doing?
//
// + Resetting the controller.
//   It is resetting the MAC controller (not a full PHY reset).
//
// + Setting up TX support and Setting up RX support:  
//   It is setting up the MAC datapaths (TX and RX rings, control registers).
//
// + Link management:
//   It is requesting link up from the PHY (via SLU).  
//
// + Interrupts  
//   It is enabling interrupts so the driver can react to events.
//

int 
DDINIT_e1000 ( 
    unsigned char bus, 
    unsigned char dev, 
    unsigned char fun, 
    struct pci_device_d *pci_device )
{
// #todo: Describe here the steps for the driver initialization.
// +
// +
// +

    register uint32_t i=0;  // loop
    uint32_t data=0;        // pci info 
    unsigned short Vendor=0;
    unsigned short Device=0;
    unsigned long phy_address=0;
    unsigned long virt_address=0;
    unsigned short tmp16=0;
    uint32_t Val=0;

    int ValidIntelVendor = FALSE;
    int ValidIntelDevice = FALSE;

    // #debug
    PROGRESS ("DDINIT_e1000:\n");
    printk   ("DDINIT_e1000:\n");
    //printk("b=%d d=%d f=%d \n", D->bus, D->dev, D->func );
    //printk("82540EM Gigabit Ethernet Controller found\n");

    e1000_initialized = FALSE;
    e1000_tx_counter=0;
    e1000_rx_counter=0;

// NIC Intel.
// #importante
// Devemos falhar antes de alocarmos memória para a estrutura.
// #todo
// Fazer uma lista de dispositivos Intel suportados por esse driver.
// +usar if else.

    data = (uint32_t) pci_ReadPCIConfigAddr( bus, dev, fun, 0 );
    Vendor = (unsigned short) (data       & 0xffff);
    Device = (unsigned short) (data >> 16 & 0xffff);


    /*
    //old
    if ( Vendor != 0x8086 || Device != 0x100E )
    {
        debug_print("DDINIT_e1000: Expected 82540EM\n");
        panic      ("DDINIT_e1000: Expected 82540EM\n");
    }
    */

    // #debug
    printk("Vendor=%x | Device=%x \n", Vendor, Device );

// ---------
// Valid vendor
    if (Vendor == 0x8086)
        ValidIntelVendor = TRUE;

// ---------
// Valid device

    switch (Device){
    
    // 82540EM
    case 0x100E:  ValidIntelDevice = TRUE;  break;
    case 0x1015:  ValidIntelDevice = TRUE;  break;

    // 82543GC
    case 0x1001:  ValidIntelDevice = TRUE;  break;
    case 0x1004:  ValidIntelDevice = TRUE;  break;

    // 82545EM
    case 0x100F:  ValidIntelDevice = TRUE;  break;
    case 0x1011:  ValidIntelDevice = TRUE;  break;

    // ...

    default:
        ValidIntelDevice = FALSE;
        break;
    };

    
// ---------

    if (ValidIntelVendor != TRUE)
        panic("DDINIT_e1000: Invalid vendor\n");
    if (ValidIntelDevice != TRUE)
        panic("DDINIT_e1000: Invalid device\n");


//
// == pci_device structure ========
//

// Let's fill the pci_device structure with the information 
// we got from the PCI configuration space.

    if ((void *) pci_device == NULL){
        panic("DDINIT_e1000: pci_device\n");
    }

    pci_device->used = TRUE;
    pci_device->magic = 1234;
    pci_device->bus  = (unsigned char) bus;
    pci_device->dev  = (unsigned char) dev;
    pci_device->func = (unsigned char) fun;
    pci_device->Vendor = (unsigned short) (data       & 0xffff);
    pci_device->Device = (unsigned short) (data >> 16 & 0xffff);

// #IMPORTANTE
// #bugbug:
// Esse driver é para placa Intel, vamos cancelar a inicialização 
// do driver se a placa não for Intel.
// 8086:100e | 82540EM Gigabit Ethernet Controller
// #todo
// Fazer uma lista de dispositivos Intel suportados por esse driver.
// +usar if else.
// já fizemos essa checagem antes.

/*
    if ( pci_device->Vendor != 0x8086 || pci_device->Device != 0x100E )
    {
        panic ("e1000_init_nic: 82540EM not found\n");
        // #bugbug: Maybe only return.
        return (int) (-1);
    }
*/

// BARs
    pci_device->BAR0 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x10 );
    pci_device->BAR1 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x14 ); 
    pci_device->BAR2 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x18 );
    pci_device->BAR3 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x1C );
    pci_device->BAR4 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x20 );
    pci_device->BAR5 = 
        (unsigned long) pci_ReadPCIConfigAddr( bus, dev, fun, 0x24 );

// IRQ line and IRQ pin (those letters).
    pci_device->irq_line = (uint8_t) pciConfigReadByte(bus, dev, fun, 0x3C);
    pci_device->irq_pin  = (uint8_t) pciConfigReadByte(bus, dev, fun, 0x3D);

// PCI-X Register Access Split?

// ==============================================

// ---------------------
// The physical address!
// #importante:
// Grab the Base I/O Address of the device
// Aqui nós pegamos o endereço dos registadores na BAR0,
// Então, logo abaixo, mapearemos esse endereço físico 
// para termos um  endereço virtual, para manipularmos os registradores. 

// #bugbug: 
// size 32bit 64bit?

    phy_address = (unsigned long) (pci_device->BAR0 & 0xFFFFFFF0);
    if (phy_address == 0){
        panic("DDINIT_e1000: Invalid phy_address\n");
    }

    // ...

// ---------------------
// The virtual address!
// Base address
// #importante:
// Mapeando para obter o endereço virtual que 
// o kernel pode manipular.
// pages.c
// #bugbug: 
// >> Isso é um improviso. Ainda falta criar rotinas melhores.

// This is the desired virtual address for E1000 Intel NIC device.
// See: x64gva.h

    virt_address = (unsigned long) NIC_INTEL_E1000_VA;

    int map_status = -1;
    map_status = 
        (int) __mapping_nic1_device_address(
                (unsigned long) phy_address,     // pa
                (unsigned long) virt_address );  // va

    if (map_status != 0){
        panic("DDINIT_e1000: on __mapping_nic1_device_address()\n");
    }

// Endereço base.
// Preparando a mesma base de duas maneiras.
// char
    unsigned char *base_address = 
        (unsigned char *) virt_address;
// #bugbug 64bit address
// #todo: Do we need to change this name?
    //unsigned long *base_address32 = 
        //(unsigned long *) virt_address; 

//
// == NIC =========================
//

// Creating the NIC structure. Valid only for the Intel device.
// see: e1000hw.h

    struct intel_nic_info_d *intel_nic;

    intel_nic = (void *) kmalloc( sizeof(struct intel_nic_info_d) );
    if ((void *) intel_nic ==  NULL){
        panic("DDINIT_e1000: intel_nic\n");
    }
    intel_nic->used = TRUE;
    intel_nic->magic = 1234;
    intel_nic->initialized = FALSE;
    intel_nic->busy = FALSE;

    // #todo: 
    // We can check against the values from the PCI and set this field up.
    intel_nic->chip_family = E1000_CHIP_UNKNOWN;

    intel_nic->link_state = 0;
    intel_nic->speed = 0;
    intel_nic->duplex = 0;

    intel_nic->pci = (struct pci_device_d *) pci_device;

    intel_nic->interrupt_count = 0;
    // We will check it later
    intel_nic->irq_line = (unsigned char) pci_device->irq_line;
    intel_nic->irq_pin  = (unsigned char) pci_device->irq_pin;

    intel_nic->input_time = 0;
    intel_nic->output_time = 0;

// The base address for the registers
    intel_nic->registers_base_address = (unsigned long) &base_address[0];

    intel_nic->use_io = FALSE;
    // intel_nic->io_base = ?;  // i/o base port.

//
// Get info
//

// We still don't know if we have eeprom
    intel_nic->has_eeprom = FALSE;

    intel_nic->mac_address[0] = 0;
    intel_nic->mac_address[1] = 0;
    intel_nic->mac_address[2] = 0;
    intel_nic->mac_address[3] = 0;
    intel_nic->mac_address[4] = 0;
    intel_nic->mac_address[5] = 0;

// Let's try to discover reading the status field!
    for ( i=0; 
          i < 1000 && !intel_nic->has_eeprom; 
          ++i ) 
    {
        Val = (uint32_t) __E1000ReadCommand(intel_nic, 0x14);
        // We have? Yes!
        if ((Val & 0x10) == 0x10){
            intel_nic->has_eeprom = TRUE; 
        }
    };

// MAC
// Let's read the MAC Address!

    uint32_t tmp=0;
    
// We can use the EEPROM!
// Get info inside the eeprom memory
    if (intel_nic->has_eeprom == TRUE) {

        tmp = __E1000ReadEEPROM(intel_nic, 0);
        intel_nic->mac_address[0] = (uint8_t)(tmp & 0xFF);
        intel_nic->mac_address[1] = (uint8_t)(tmp >> 8);

        tmp = __E1000ReadEEPROM(intel_nic, 1);
        intel_nic->mac_address[2] = (uint8_t)(tmp & 0xFF);
        intel_nic->mac_address[3] = (uint8_t)(tmp >> 8);

        tmp = __E1000ReadEEPROM(intel_nic, 2);
        intel_nic->mac_address[4] = (uint8_t)(tmp & 0xFF);
        intel_nic->mac_address[5] = (uint8_t)(tmp >> 8);

// We can't use the EEPROM.
// Get info inside the registers.
// MAC - Get the mac address directly in the registers.
// One byte each per time.

    } else if (intel_nic->has_eeprom == FALSE){

        intel_nic->mac_address[0] = (uint8_t) base_address[ 0x5400 +0 ];
        intel_nic->mac_address[1] = (uint8_t) base_address[ 0x5400 +1 ];
        intel_nic->mac_address[2] = (uint8_t) base_address[ 0x5400 +2 ];
        intel_nic->mac_address[3] = (uint8_t) base_address[ 0x5400 +3 ];
        intel_nic->mac_address[4] = (uint8_t) base_address[ 0x5400 +4 ];
        intel_nic->mac_address[5] = (uint8_t) base_address[ 0x5400 +5 ];

    }

// BUS Mastering.
// Let's enable bus mastering!
// #define PCI_COMMAND  0x04
// We really need to do it?
// Yes, get the cmd, set the bus mastering bit and write back. 
// ( bus, slot, func, PCI_COMMAND )

    uint16_t cmd=0;
    cmd = 
        (uint16_t) pciConfigReadWord ( 
                       (unsigned char) bus, 
                       (unsigned char) dev, 
                       (unsigned char) fun, 
                       (unsigned char) 0x04 );

    // IN: (bus, slot, func, PCI_COMMAND, cmd)
    if ( (cmd & 0x04) != 0x04 )
    {
        cmd |= 0x04;
        pci_WritePCIConfigAddr ( 
            (int) bus, (int) dev, (int) fun, 
            (int) 0x04, (int) cmd ); 
    }

//
// Interrupt
//

// irq line:
// Getting the irq line again and 
// checking if it matches the value we got early.

    unsigned char irq_line = (unsigned char) pciGetInterruptLine(bus, dev);
    if (irq_line != pci_device->irq_line)
        panic("e1000: irq_line");

    //#debug
    //printk("irqline %d\n", irq_line);   
    //printk("pci_device->irq_line %d\n", pci_device->irq_line);   

    if (irq_line < E1000_IRQ_MIN || irq_line > E1000_IRQ_MAX)
    {
        panic("e1000: Invalid irq line\n");
    }


// #ps
// We are using a worker in assembly
// to create a new entry in the IDT for the Intel NIC.
// But maybe we can use a worker in C to do the same thing.

    __e1000_setup_irq(irq_line);

// Saving in the Intel NIC structure
    intel_nic->irq_line = (unsigned char) pci_device->irq_line;
    intel_nic->irq_pin  = (unsigned char) pci_device->irq_pin;

//
// Reset the controller
//

// Actually we are only initializing with our preferences
    __e1000_reset_controller(intel_nic);


// #test
// Moving it from the handler to the initialization routine.
// We need to do it one here and not in every interrupt.

    // __E1000WriteCommand( intel_nic, REG_INTERRUPT_MASK_SET, 1 );


// This structure is initialized
    intel_nic->initialized = TRUE;

// Let's save the pointer for the current nic
    currentNIC = intel_nic;

//
// #test
// At this point we gotta plug this NIC device driver into
// a network interface
//


// #todo
// #test

    if ((void*) CurrentNetworkInterface != NULL)
    {
        CurrentNetworkInterface->priv_nic = 
            (struct intel_nic_info_d *) intel_nic;
    }


// Global flag
    e1000_initialized = TRUE;

    //printk ("e1000_init_nic: Test #breakpoint\n");
    //while(1){ asm("hlt"); }

    return 0;  // OK
}

