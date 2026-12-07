
#include <kernel.h>

// ---------------------------------------------
// Active keymap pointers
// These point to the currently selected layout tables.
// By default they are NULL until ibroker_set_keymap() is called.

// #important:
// It need to be initialized.
// It happens in ibroker.c

unsigned char *keymap_normal   = NULL;
unsigned char *keymap_shift    = NULL;
unsigned char *keymap_ctrl     = NULL;
unsigned char *keymap_altgr    = NULL;
unsigned char *keymap_extended = NULL;

// ---------------------------------------------
// Plug in a layout
// IN: addresses of normal, shift, ctrl, and altgr tables.
// Example: set_keymap(abnt2_normal, abnt2_shift, abnt2_ctrl, abnt2_altgr);

void 
kbdmaps_set_keymap(
    unsigned char *p_normal,
    unsigned char *p_shift,
    unsigned char *p_ctrl,
    unsigned char *p_altgr,
    unsigned char *p_extended )
{
    keymap_normal   = p_normal;
    keymap_shift    = p_shift;
    keymap_ctrl     = p_ctrl;
    keymap_altgr    = p_altgr;
    keymap_extended = p_extended; // new
}

