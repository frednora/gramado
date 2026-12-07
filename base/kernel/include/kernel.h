// kernel.h
// Gramado OS headers.
// Created by Fred Nora.

// System states:
// What is the moment in the kernel's journey.
// system_state is about the big phases of the kernel’s life.

/*
SYSTEM_NULL:
+ Nothing

SYSTEM_PREINIT:
+ Getting info from bootloader tables.
+ Setup global, and configurations.
+ Starting serial debug support and virtual console support.

SYSTEM_BOOTING:
+ The system is starting ...

SYSTEM_RUNNING:
+ The system is running

SYSTEM_SCHEDULING:
+ The system is scheduling ...

SYSTEM_RESTART:
+ The system is running the routine to restart the kernel
+ The system is running the reboot routine

SYSTEM_POWEROFF:
+ The system is running the poweroff routine

SYSTEM_ABORTED:
+ The system was aborted ... ex: initialization fail

SYSTEM_PANIC:
+ Running the panic routine.

SYSTEM_DEAD:
+ The initialization fail and we are
+ halted for ever.

*/

// System states
#define SYSTEM_NULL        0
#define SYSTEM_PREINIT     1
#define SYSTEM_BOOTING     2
#define SYSTEM_RUNNING     3
#define SYSTEM_SCHEDULING  4
#define SYSTEM_RESTART     5
#define SYSTEM_POWEROFF    6
#define SYSTEM_ABORTED     7
#define SYSTEM_PANIC       8
#define SYSTEM_DEAD        9

extern int system_state;

// ============================

#define CURRENT_ARCH_X86      1000
#define CURRENT_ARCH_X86_64   1001
// ...

// Order:
// configuration, libc, devices ...


// == OS Configuration ========
#include "../../admin/product.h"    // Product type
#include "../../admin/version.h"    // Product version
#include "../../admin/utsname.h"    // System and machine
#include "../../admin/u.h"          // System, machine and user.

// Canonical definitions for Gramado Kernel
#include "gramdef.h"

// == kernel Configuration ========
#include "config/config.h"    // Select components

// -------

//#include "../garden/entry/arm/arch.h"
#include "../garden/entry/x86_64/arch.h"


//
// Core control sys/
//

#include "../gthouse/sys/mode.h"
#include "../gthouse/sys/irql.h"    // Micro moments related with interrupts.
#include "../gthouse/sys/system.h"
#include "../gthouse/sys/klimits2.h"

#include "../gthouse/sys/globals.h"

#include "../gthouse/sys/bootblk/bootblk.h"

// ==================================
// halls/dev/exec/ke/
#include "../halls/dev/exec/ke/intake/sync.h"

// ===============================
// hal/
#include "../halls/dev/exec/ke/hal/x86_64/gwd.h"  // whatch dogs.
#include "../halls/dev/exec/ke/hal/pints.h"       // profiler

// ===============================
#include "../halls/dev/exec/ke/x64init.h"  // x64 kernel initialization


// BSP processor initialization
#include "../garden/entry/kmain.h"
// AP processor initialization
#include "../garden/entry/apmain.h"


// ===============================
// sys/
#include "../gthouse/sys/info.h"
#include "../gthouse/sys/request.h"

#include "../gthouse/sys/klog/klog.h"

// ==================================
// halls/dev/exec/ke/
// Gramado configuration.
#include "../halls/dev/exec/ke/hal/jiffies.h"


// Kernel objects
#include "../gthouse/sys/kobject.h"

// ==================================
// libk/
// kernel-side support for libc implementation.


#include "../gthouse/libk/utsname.h"
#include "../gthouse/libk/ktypes.h"
#include "../gthouse/libk/ktypes2.h"
#include "../gthouse/libk/ascii.h"
#include "../gthouse/libk/kstdarg.h"
#include "../gthouse/libk/kerrno.h"
#include "../gthouse/libk/kcdefs.h"
#include "../gthouse/libk/kstddef.h"
#include "../gthouse/libk/klimits.h"
#include "../gthouse/libk/kstdio.h"
#include "../gthouse/libk/printk/printk.h"
#include "../gthouse/libk/kstdlib.h"
#include "../gthouse/libk/kstring.h"
#include "../gthouse/libk/kctype.h"
#include "../gthouse/libk/kiso646.h"
#include "../gthouse/libk/ksignal.h"
#include "../gthouse/libk/kunistd.h"
#include "../gthouse/libk/kfcntl.h"
#include "../gthouse/libk/kioctl.h"
#include "../gthouse/libk/kioctls.h"
#include "../gthouse/libk/ktermios.h"
#include "../gthouse/libk/kttydef.h"
// Wrapper for libk
#include "../gthouse/libk/libk.h"


// ==================================
// halls/dev/exec/ke/
// Globals. PIDs support.

#include "../halls/dev/exec/ke/process/kpid.h"


// ==================================
// dev/req/mm/
// Memory management.
#include "../halls/dev/req/mm/mmsize.h"
#include "../halls/dev/req/mm/x86_64/x64gpa.h"
#include "../halls/dev/req/mm/x86_64/x64gva.h"
#include "../halls/dev/req/mm/memmap.h" 
#include "../halls/dev/req/mm/x86_64/intelmm.h"
#include "../halls/dev/req/mm/mmblock.h"
#include "../halls/dev/req/mm/mmusage.h"
#include "../halls/dev/req/mm/x86_64/x64mm.h"
#include "../halls/dev/req/mm/slab.h"
#include "../halls/dev/req/mm/x86_64/paging.h"
#include "../halls/dev/req/mm/mmft.h"
#include "../halls/dev/req/mm/mmpool.h"
#include "../halls/dev/req/mm/mmglobal.h"  // Deve ficar mais acima.
#include "../halls/dev/req/mm/heap.h"      // Heap pointer support.
#include "../halls/dev/req/mm/aspace.h"    // Address Space, (data base account).
#include "../halls/dev/req/mm/bank.h"      // Bank. database
#include "../halls/dev/req/mm/mm.h"

// ==================================
// hal/
#include "../halls/dev/exec/ke/hal/x86_64/ports64.h"
#include "../halls/dev/exec/ke/hal/x86_64/cpu.h"
#include "../halls/dev/exec/ke/hal/x86_64/tss.h"
#include "../halls/dev/exec/ke/hal/x86_64/x64gdt.h"
#include "../halls/dev/exec/ke/hal/x86_64/x64.h"
#include "../halls/dev/exec/ke/hal/detect.h"

#include "../halls/dev/exec/ke/intake/disp/x86_64/x64excep.h"

// ==================================
// virt/

#include "../gthouse/sys/virt/runtime.h"
#include "../gthouse/sys/virt/hv.h"

// ==========================================
#include "../halls/platform/acpi/acpi.h"
#include "../halls/platform/mps/mps.h"

// ==========================================
// hal/arm/
// #include "../halls/dev/exec/ke/hal/arm/archhal.h"

// ==========================================
// hal/x86_64/
#include "../halls/dev/exec/ke/hal/x86_64/cpuid.h"
#include "../halls/dev/exec/ke/hal/x86_64/up/up.h"
#include "../halls/dev/exec/ke/hal/x86_64/smp/x64smp.h"
#include "../halls/dev/exec/ke/hal/x86_64/smp/apic.h"
#include "../halls/dev/exec/ke/hal/x86_64/smp/apictim.h"
#include "../halls/dev/exec/ke/hal/x86_64/smp/ioapic.h"
#include "../halls/dev/exec/ke/hal/x86_64/pic.h"
#include "../halls/dev/exec/ke/hal/x86_64/pit.h"
#include "../halls/dev/exec/ke/hal/x86_64/rtc.h"
#include "../halls/dev/exec/ke/hal/x86_64/breaker.h"
#include "../halls/dev/exec/ke/hal/x86_64/archhal.h"

// Top level header for hal/
#include "../halls/dev/exec/ke/hal/hal.h"

// ==================================
// platform/
// bus

#include "../halls/platform/bus/pci/pci.h"
//#include "../halls/platform/bus/usb/usb.h"
// The wrapper for bus support
#include "../halls/platform/bus/bus.h"

// ==================================
// dev/per/
// io
#include "../halls/dev/per/io.h"

// ==================================
// Devices
// primeiro char, depois block, depois network.

//
// Character devices
//

// tty
#include "../halls/chardev/tty/ttyldisc.h"
#include "../halls/chardev/tty/ttydrv.h"
#include "../halls/chardev/tty/tty.h"
#include "../halls/chardev/tty/pty.h"

#include "../halls/chardev/console/console.h"

// hw stuff - display device
#include "../halls/chardev/display/dc.h"
#include "../halls/chardev/display/rop.h"

// display device support
#include "../halls/chardev/display/display.h"

// bootloader display device
#include "../halls/chardev/display/bldisp/bldisp.h"

// qemu display device
#include "../halls/chardev/display/qemudisp/qemudisp.h"

// ==================================
// dev/per/
#include "../halls/dev/per/dev00.h"

// ==================================
// halls/dev/exec/ke/
#include "../halls/dev/exec/ke/intake/ipc/msgcode.h"

// ==================================
// gthouse/wink/ 

// gdi - Graphics Engine
#include "../gthouse/wink/gdi/gre/color.h"
#include "../gthouse/wink/gdi/gre/font.h"
#include "../gthouse/wink/gdi/gre/bg.h"
#include "../gthouse/wink/gdi/gre/pixel.h"
#include "../gthouse/wink/gdi/gre/char.h"
#include "../gthouse/wink/gdi/gre/text.h"
#include "../gthouse/wink/gdi/gre/line.h"
#include "../gthouse/wink/gdi/gre/rect.h"
#include "../gthouse/wink/gdi/gre/bitblt.h"
#include "../gthouse/wink/gdi/gre/surface.h"
#include "../gthouse/wink/gdi/gre/gre.h"
#include "../gthouse/wink/gdi/dispsrv.h"
// Top level header for gdi/
#include "../gthouse/wink/gdi/gdi.h"


// evi - Event Interface
#include "../gthouse/wink/user/evi/obroker.h"
#include "../gthouse/wink/user/evi/output.h"
#include "../gthouse/wink/user/evi/ibroker.h"
#include "../gthouse/wink/user/evi/input.h"

// emergeny shell
#include "../gthouse/wink/user/shell.h"

// window
#include "../gthouse/wink/user/window.h"
// os shell
#include "../gthouse/wink/user/osshell.h"
// ===========

// Callback support
#include "../halls/dev/exec/ke/intake/disp/callback.h"

// ==================================

// chardev/
// Serial port. (COM).
#include "../halls/chardev/serial/serial.h"

#include "../halls/chardev/vk.h"
#include "../halls/chardev/kbdmaps/kbdmaps.h"
#include "../halls/chardev/kbdmaps/ptbr/mapabnt2.h"
// ...

// i8042 (PS/2)

// hw support
#include "../halls/chardev/i8042/ps2khw/ps2khw.h"
#include "../halls/chardev/i8042/ps2mhw/ps2mhw.h"

// interfaces
#include "../halls/chardev/i8042/ps2kbd.h"
#include "../halls/chardev/i8042/ps2mouse.h"

#include "../halls/chardev/i8042/i8042.h"


// blkdev/
// Block devices
// ata, sata

#include "../halls/dev/per/blkdev/ata/atadsk_r.h"
#include "../halls/dev/per/blkdev/ata/atadsk_w.h"
#include "../halls/dev/per/blkdev/ata/atapci.h"
#include "../halls/dev/per/blkdev/ata/ata.h"

#include "../halls/dev/per/blkdev/ahci/ahci.h"

// Storage manager.
#include "../halls/dev/per/blkdev/storage.h"

// netdev/
// Network devices

// #ps: Common. Needs to be before the devices
#include "../halls/dev/per/netdev/common/nic00.h"

// e1000 - nic intel
#include "../halls/dev/per/netdev/e1000/e1000hw.h"
#include "../halls/dev/per/netdev/e1000/e1000.h"
// ...


// #ps: needs to be after the devices
#include "../halls/dev/per/netdev/nic.h"

// ==================================
// net/

// (network, protocols and socket)
// network
#include "../gthouse/net/mac.h"
#include "../gthouse/net/host.h"
#include "../gthouse/net/in.h"
#include "../gthouse/net/un.h"

//
// Protocols
//

// Ethernet
#include "../gthouse/net/ethernet/ethernet.h"

// Firewall
#include "../gthouse/net/firewall/firewall.h"

// =================================
// ipv4/
#include "../gthouse/net/ipv4/arp.h"
#include "../gthouse/net/ipv4/ipv4.h"
#include "../gthouse/net/ipv4/tcp.h"
#include "../gthouse/net/ipv4/udp.h"
#include "../gthouse/net/ipv4/dhcp.h" 
#include "../gthouse/net/ipv4/icmp.h" 

// =================================
// ipv6/

// Network
#include "../gthouse/net/nports.h"     //(network) Network Ports  (sw)
#include "../gthouse/net/inet.h"
#include "../gthouse/net/sockint.h"  //
#include "../gthouse/net/socket.h"   // last always
#include "../gthouse/net/domain.h"
#include "../gthouse/net/ifconfig/netif.h"  // Network interface
// Top level header for net/
#include "../gthouse/net/net.h"     //(network) Gerenciamento de rede.  


// ----------------------
// Last:
// Device interface.
// Device manager.
#include "../halls/dev/per/dev.h"

// ==================================
// fs/
// File system (After the devices)

#include "../gthouse/fs/path.h"
#include "../gthouse/fs/fat/fat16.h"
#include "../gthouse/fs/fat/fat.h"
#include "../gthouse/fs/inode.h"
#include "../gthouse/fs/exec_elf.h"
#include "../gthouse/fs/pipe.h"
#include "../gthouse/fs/files.h"
// Top level header for fs/
#include "../gthouse/fs/fslib.h"
#include "../gthouse/fs/fsbp.h"
#include "../gthouse/fs/search.h"
#include "../gthouse/fs/fsload.h"
#include "../gthouse/fs/fs.h"

// ==================================
#include "../halls/res.h"


#include "../halls/dev/exec/ke/process/prio.h"     // Process priority

// ==================================
// intake/
#include "../halls/dev/exec/ke/intake/quantum.h"  // Quantum
#include "../halls/dev/exec/ke/intake/image.h"
#include "../halls/dev/exec/ke/intake/disp/x86_64/x64cont.h"
#include "../halls/dev/exec/ke/intake/disp/ts.h"
#include "../halls/dev/exec/ke/intake/sched/queue.h"
#include "../halls/dev/exec/ke/intake/intake.h"
#include "../halls/dev/exec/ke/intake/disp/x86_64/x64spawn.h"
#include "../halls/dev/exec/ke/intake/disp/spawn.h"
#include "../halls/dev/exec/ke/intake/disp/dispatch.h"

// Thread
#include "../halls/dev/exec/ke/intake/thread.h"
#include "../halls/dev/exec/ke/intake/ithread.h"

// Process
#include "../halls/dev/exec/ke/process/te.h"
#include "../halls/dev/exec/ke/process/clone.h"

// Thread
#include "../halls/dev/exec/ke/intake/ipc/ipc.h"


//
// sched/
//

#include "../halls/dev/exec/ke/intake/sched/schedq.h"
#include "../halls/dev/exec/ke/intake/sched/idle.h"
// Top level header for sched/
#include "../halls/dev/exec/ke/intake/sched/sched.h"

// Top level header for ke/
#include "../halls/dev/exec/ke/ke.h"

// ==================================
// The user interactions
#include "../gthouse/wink/user/user.h"

// Top level header for wink/
// Exporting some wink functions to the other modules
// inside the base kernel.
#include "../gthouse/wink/wink.h"

// Reboot system.
#include "../gthouse/sys/reboot.h"
// Kernel layers. (Work in progress)
#include "../gthouse/sys/layers.h"

// -------------------------------
// mod/
// Ring 0 kernel modules.

#include "../gthouse/sys/mod/public.h"
// Top level header for mod/
#include "../gthouse/sys/mod/mod.h"

// The handlers for the services.
// Main service inteface.
// It is a mirror for the libc functions in ring 3 and 
// some other Gramado specific APIs.

// Top level header for sys/
#include "../gthouse/sys/sys.h"
#include "../gthouse/sys/go.h"

// -------------------------------
// sci - System Call Interface

// The definitions for the syscall numbers
#include "../gthouse/sys/sci/sci0.h"
#include "../gthouse/sys/sci/sci1.h"
#include "../gthouse/sys/sci/sci2.h"
#include "../gthouse/sys/sci/sci3.h"
#include "../gthouse/sys/sci/x64sc.h" 


// ==================================

#include "../gthouse/sys/wrappers.h"
#include "../gthouse/sys/panic.h"

// ==================================
// cont/
// cgroups and namespaces

#include "../gthouse/sys/cont/cg.h"
#include "../gthouse/sys/cont/ns.h"
// Top level header for cont/
#include "../gthouse/sys/cont/cont.h"

// ==================================
// gramnet/

#include "../gthouse/gramnet/http.h"
#include "../gthouse/gramnet/gprot.h"
// ...
#include "../gthouse/gramnet/gramnet.h"


// Core module.
// It controls the resorces in halls/.
#include "../gthouse/core.h"


