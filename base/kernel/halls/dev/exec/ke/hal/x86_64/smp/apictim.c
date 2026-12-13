// apictim.c
// APIC support timer.
// History:
// 2023 - Original ported from Sirius OS, created by Nelson Cole.
// ...


#include <kernel.h>


// The value 0x3 is an APIC register encoding, not the actual divisor 16.
#define APIC_TIMER_DIVISOR_ENCODING    0x3


#define APIC_TIMER_NULL  0

#define APIC_TIMER_CONFIG_DATA_LVT(TimerMode,Mask,TriggerMode,Remote,InterruptInput,DeliveryMode,Vector)(\
(((unsigned int)(TimerMode)      &  0x3 ) << 17) |\
(((unsigned int)(Mask)           &  0x1 ) << 16) |\
(((unsigned int)(TriggerMode)    &  0x1 ) << 15) |\
(((unsigned int)(Remote)         &  0x1 ) << 14) |\
(((unsigned int)(InterruptInput) &  0x1 ) << 13) |\
(((unsigned int)(DeliveryMode)   &  0x7 ) <<  8) |\
( (unsigned int)(Vector)         & 0xff )\
)



// This variable stores the number of LAPIC counter decrements 
// observed during calibration, not OS timer ticks.
static unsigned int apic_elapsed_counts=0;


static unsigned int __apictim_read_command(unsigned short addr, int lapic_info_id);
static void __apictim_write_command(unsigned short addr,unsigned int val, int lapic_info_id);

// #todo: Move from this document.
static void __pit_prepare_oneshot_delay(int hz);
static void __pit_wait_for_timeout(void);

//---------------------------------


// apictim.c

// Configure LAPIC timer in periodic mode.
// Pass `masked = 1` to start masked, `masked = 0` to start unmasked.
void 
apic_timer_setup_periodic(
    unsigned int vector, 
    int masked, 
    int lapic_info_id )
{
    unsigned int val =
        APIC_TIMER_CONFIG_DATA_LVT(
            1,               // TimerMode: periodic
            masked ? 1 : 0,  // Mask bit
            APIC_TIMER_NULL,
            APIC_TIMER_NULL,
            0,               // TriggerMode: edge
            APIC_TIMER_NULL,
            vector & 0xFF    // Vector (e.g. 220)
        );

    __apictim_write_command(LAPIC_LVT_TIMER, val, lapic_info_id);
}


/*
PC Speaker Control:
Port 0x61 is used to control the PC speaker. 
By setting bit 0 of this port, the output of timer 2 on the PIT 
can be connected directly to the speaker. 
This allows the speaker to produce sound based on the timer’s output1.

PIT Channel 2 Gate Control:
Port 0x61 also controls the gate input for PIT channel 2. 
Specifically, bit 0 of this port can be used to enable or disable 
the input signal to channel 2 of the PIT2.

These functions are crucial for generating sounds and managing timing operations in a PC.
*/

// The function doesn't sleep; it only programs the PIT.
static void __pit_prepare_oneshot_delay(int hz)
{
    int val = 0;
    unsigned int divisor = 1193182/hz;

// Initialize PIT Ch 2 in one-shot mode
// waiting 1 sec could slow down boot time considerably,
// so we'll wait 1/100 sec, and multiply the counted ticks

// 0xB2
// 10 | 11 | 001 | 0
// Channel 2 | word | mode | 16bit binary

    val = (in8(0x61) & 0xFD) | 0x1;
    out8(0x61, val);
    out8(0x43, 0xB2);

    out8(0x42,(unsigned char)(divisor & 0xFF));		  // LSB
    io_delay();
    out8(0x42,(unsigned char)(divisor >> 8) & 0xFF);  // MSB
}

// This one actually waits until the PIT expires.
static void __pit_wait_for_timeout(void)
{
    int val = 0;

// Reset PIT one-short counter (start counting)
    val = (in8(0x61) & 0xFE);
    out8(0x61, val);  // gate low
    val = val | 1;
    out8(0x61, val);  // gate high

// Now wait until PIT counter reaches zero
    while ((in8(0x61) & 0x20) == 0)
    {
    };
}

void apic_timer_set_initial_count(int value, int lapic_info_id)
{
    __apictim_write_command( 
        LAPIC_INITIAL_COUNT_TIMER, 
        value, 
        lapic_info_id 
    );
}

// #todo: 
// Definir porta 70h usada nesse arquivo. ??
static unsigned int __apictim_read_command(unsigned short addr, int lapic_info_id)
{
    if( (void *) lapic_info[lapic_info_id].lapic_va == NULL ){
        panic("__apictim_read_command: lapic_info[lapic_info_id].lapic_va\n");
    }

    return *( (volatile unsigned int *)(lapic_info[lapic_info_id].lapic_va + addr));
}

static void __apictim_write_command(unsigned short addr,unsigned int val, int lapic_info_id)
{
    if( (void *) lapic_info[lapic_info_id].lapic_va == NULL ){
        panic("__apictim_write_command: lapic_info[lapic_info_id].lapic_va\n");
    }

    *( (volatile unsigned int *)(lapic_info[lapic_info_id].lapic_va + addr)) = val;
}

void apic_timer_unmask(int lapic_info_id)
{
    unsigned int data = 
        __apictim_read_command(LAPIC_LVT_TIMER, lapic_info_id);

    __apictim_write_command( 
        LAPIC_LVT_TIMER, 
        data & 0xFFFEFFFF, 
        lapic_info_id );

	//Divide Configuration Register, to divide by 128 0xA divide by 32 0x8
	//local_apic_write_command( APIC_DIVIDE_TIMER, 0xA);

	// Initial Count Register
	//local_apic_write_command( APIC_INITIAL_COUNT_TIMER, 12345);
	
}

void apic_timer_mask(int lapic_info_id)
{
	unsigned int data = __apictim_read_command(LAPIC_LVT_TIMER, lapic_info_id);
	__apictim_write_command( 
        LAPIC_LVT_TIMER, 
        data | 1 << 16, 
        lapic_info_id 
    );
}

//
// $
// INITIALIZATION
//

// Initialize apic timer
// Called by apic_initialize() in apic.c.
// + make a test using one shot mode
// + setup for periodic mode

int apictim_initialize(int lapic_info_id)
{

// #todo #bugbug
// e o timer precisa mudar o vetor 
// pois 32 ja esta sendo usado pela redirection table.

// --------------------------------------------------
// 1 - Program LVT Timer for one‑shot mode 
// (vector currently 32, you’ll change to 220):
// Map APIC timer to an interrupt, and by that 
// enable it in one-shot mode.
    unsigned int val = 
        APIC_TIMER_CONFIG_DATA_LVT(
            0,  // one-shot mode
            0,  // Unmasked = 0
            APIC_TIMER_NULL,
            APIC_TIMER_NULL,
            0,
            APIC_TIMER_NULL,
            LVT_TIMER_VECTOR  //  (Vector) ex: 220
            );
    __apictim_write_command(LAPIC_LVT_TIMER, val, lapic_info_id);

// --------------------------------------------------
// Step 2 (calibration): divide by 16
// 2 -Set divide configuration:
// Divide Configuration Register, to divide by 16

    __apictim_write_command(
        LAPIC_DIVIDE_TIMER, 
        APIC_TIMER_DIVISOR_ENCODING,  // 0x3 
        lapic_info_id
    );


// --------------------------------------------------
// 3 - Prepare PIT for sleep (calibration aid):
// Programs PIT channel 2 to generate a short delay (here, 1/100 sec).
// Prepare the PIT to sleep for 10ms (10000µs)
// 1193180/100 Hz
    __pit_prepare_oneshot_delay(100);
    //__pit_prepare_oneshot_delay(1000);

// == RESET ======================================================
// 4 - Reset LAPIC timer (Initial Count = 0xFFFFFFFF):
// Reset APIC Timer (set counter to -1)
// Starts the LAPIC timer counting down from max.
    __apictim_write_command( LAPIC_INITIAL_COUNT_TIMER, 0xFFFFFFFF, lapic_info_id );

// 5 - Read Current Count to measure elapsed ticks:
// This gives you how many ticks elapsed during the PIT sleep. 
// That’s the calibration step.
// Right after the RESET
// Get current counter value.
    apic_elapsed_counts = 
        __apictim_read_command(LAPIC_CURRENT_COUNT_TIMER, lapic_info_id);
// It is counted down from -1, make it positive
    apic_elapsed_counts = (0xFFFFFFFF - apic_elapsed_counts);
    apic_elapsed_counts++;
    printk("Current count: {%d}\n", apic_elapsed_counts);


// -- SLEEP ------------------------------------------------
// 6 - Perform PIT sleep:
// Actually waits for the PIT one‑shot to expire.
// Perform PIT-supported sleep

    __pit_wait_for_timeout();


// == STOP ======================================================
// 7 - Stop LAPIC timer (mask it):
// Masks the LVT Timer entry.
    __apictim_write_command( LAPIC_LVT_TIMER, (1 << 16), lapic_info_id );

// 8 - Read Current Count again:
// Another calibration sample, printed out.
// Right after the STOP
// Get current counter value.
    apic_elapsed_counts = 
        __apictim_read_command(LAPIC_CURRENT_COUNT_TIMER, lapic_info_id);
// It is counted down from -1, make it positive
    apic_elapsed_counts = (0xFFFFFFFF - apic_elapsed_counts);
    apic_elapsed_counts++;
    printk("Current count: {%d}\n", apic_elapsed_counts);

// ========================================================

// --------------------------------------------------
// 9 - Reprogram LVT Timer for periodic mode, masked:
// Finally re-enable timer in periodic mode. But MASKED.
// Sets up periodic ticks, but masked until we unmask later.
	val = 
	    APIC_TIMER_CONFIG_DATA_LVT(
	        1,  // Periodic mode
	        1,  // Masked = 1
	        APIC_TIMER_NULL,
	        APIC_TIMER_NULL,
	        0,
	        APIC_TIMER_NULL,
	        LVT_TIMER_VECTOR  //  (Vector) ex: 220
            );
    __apictim_write_command(LAPIC_LVT_TIMER, val, lapic_info_id);

// --------------------------------------------------
// Step 10 (runtime): divide by 128   <-- the bug
// 10 - Set divide register again (optional, hardware quirk):
// Setting divide value register again not needed by the manuals
// Although I have found buggy hardware that required it
// divide by 128
// Option: 0x3

// Value  Divide by
// 0x0	  2
// 0x1	  4
// 0x2	  8
// 0x3	  16   1 ms (1000 ticks)
// 0x8	  32
// 0x9	  64
// 0xA	  128  8 ms (125 ticks)
// 0xB	  1

// Keep a single constant for the divisor.

    __apictim_write_command(
        LAPIC_DIVIDE_TIMER, 
        APIC_TIMER_DIVISOR_ENCODING,  // 0x3 
        lapic_info_id 
    );


// --------------------------------------------------
// 11 - Load Initial Count for periodic ticks:
// This is the reload value for periodic mode.
// Now eax holds appropriate number of ticks, 
// use it as APIC timer counter initializer.

// LAPIC counts consumed per millisecond.
    unsigned int apic_counts_per_ms = apic_elapsed_counts / 10;
    __apictim_write_command(
        LAPIC_INITIAL_COUNT_TIMER, 
        apic_counts_per_ms,    // #important
        lapic_info_id 
    );

    //apic_elapsed_counts = 1000;
    //__apictim_write_command(LAPIC_INITIAL_COUNT_TIMER, apic_elapsed_counts, lapic_info_id);

    // #test: Save it
    lapic_info[lapic_info_id].apic_counts_per_ms = apic_counts_per_ms;
    //lapic_info[lapic_info_id].apic_timer_frequency_hz = apic_counts_per_ms * 1000;
    // reload_count = lapic_info[id].apic_timer_frequency_hz / 1000;

// APIC frequency after division ≈ 238,034,000 Hz
// reload_count = 238,034
// 238,034,000 / 238,034
// = 1000 Hz

// Example in Virtualbox
// 238034 × 1000
// = 238,034,000 ticks/s
// ≈ 238 MHz
// 238,034 timer counts
// 238,034 counts/interrupt
// 238,034,000 counts/sec
// 1000 interrupts/sec
// which is exactly a 1 ms periodic timer.
// APIC frequency = 238 MHz
// Timer reload = 238034
// Interrupt rate =
// 238,034,000 / 238,034
// = 1000 Hz
// 1000 timer IRQs/sec

// Example in Qemu
//108,724 * 1000
//≈ 109 MHz


//VirtualBox:
//238,034 * 1000
//≈ 238 MHz

//QEMU:
//108,724 * 1000
//≈ 109 MHz

// Platform    APIC Timer Clock  Interrupt Rate
// VirtualBox  ~238 MHz          1000 Hz
// QEMU        ~109 MHz          1000 Hz


// #test
// Unmask the apic timer.
// It still needs the sti instruction
// #bugbug: maybe its unsafe to do this here 
// it needs to be at the end of the kernel initialization.
    if (CONFIG_UNMASK_APICTIMER == 1)
        apic_timer_unmask(lapic_info_id);
    apic_SPINLOCK = FALSE;  // Unlocked

    return 0;
}

