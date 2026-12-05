// mapabnt2.c
// Ring0 keymap support for ABNT2 (Brazilian) keyboards.
// Created by Fred Nora.

/*
 * Overview
 *
 * Four tables, all indexed by the scancode (set 1, make code, bit 7 clear):
 *
 *   map_abnt2[]       normal layer   (no modifiers)
 *   shift_abnt2[]     shift layer    (Shift held)
 *   ctl_abnt2[]       control layer  (Ctrl held)
 *   extended_abnt2[]  extended keys  (scancodes sent with the E0 prefix)
 *
 * Each entry is an ASCII character or a VK_* code (one byte).
 * A value of 0 means "no key / not mapped".
 *
 * How the broker uses them (see ibroker.c, wmRawKeyEvent):
 *   - Modifier and function keys are always looked up in map_abnt2[].
 *   - Typing keys use shift_abnt2[] when Shift is active. Caps Lock only
 *     inverts the case of letters (caps XOR shift).
 *   - When Ctrl is active, ctl_abnt2[] overrides the result.
 *   - Keys with the E0 prefix use extended_abnt2[].
 *
 * Notes on this version:
 *   - Entries use designated initializers ([index] = value), so every row
 *     is anchored to its scancode and the compiler rejects any index that
 *     is outside ABNT2_CHARMAP_SIZE.
 *   - Entries that do not exist on an ABNT2 keyboard were removed
 *     (leftovers from the old pccons tables).
 *   - The comments are ASCII only, to avoid encoding problems.
 */

#include <kernel.h>

// ---------------------------------
// Characters outside plain ASCII.
// The values are unchanged from the previous version (CP437/CP850 for the
// cedilla, 168 for the diaeresis). The named macros make it easy to
// switch the whole file to another encoding later (Latin-1: 0xE7 / 0xC7).
// Keep the broker in sync: it needs to know the lowercase cedilla is a
// letter, so that Caps Lock affects it.

#ifndef ABNT2_CCEDIL_LC
#define ABNT2_CCEDIL_LC    135   // c-cedilla (lowercase)
#endif
#ifndef ABNT2_CCEDIL_UC
#define ABNT2_CCEDIL_UC    128   // C-cedilla (uppercase)
#endif
#ifndef ABNT2_DIAERESIS
#define ABNT2_DIAERESIS    168   // diaeresis (shift + 6)
#endif

// ---------------------------------
// map_abnt2[]
// Normal layer. Used when no modifier is active.
// Also used for all modifier, lock and function keys.

unsigned char map_abnt2[ABNT2_CHARMAP_SIZE] = {

// 0x00 ~ 0x0F
    [0x00] =
    0,                  // 0x00 (none)
    0x1B,               // 0x01 Escape
    '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',  // 0x02 ~ 0x0B
    '-',                // 0x0C
    '=',                // 0x0D
    VK_BACKSPACE,       // 0x0E
    VK_TAB,             // 0x0F

// 0x10 ~ 0x1F
    [0x10] =
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p',  // 0x10 ~ 0x19
    VK_ACUTE,           // 0x1A dead acute / grave (not composed yet)
    '[',                // 0x1B
    VK_RETURN,          // 0x1C
    VK_LCONTROL,        // 0x1D
    'a',                // 0x1E
    's',                // 0x1F

// 0x20 ~ 0x2F
    [0x20] =
    'd', 'f', 'g', 'h', 'j', 'k', 'l',                 // 0x20 ~ 0x26
    ABNT2_CCEDIL_LC,    // 0x27 c-cedilla
    '~',                // 0x28 dead tilde / circumflex (not composed yet)
    '\'',               // 0x29 apostrophe (left of '1')
    VK_LSHIFT,          // 0x2A
    ']',                // 0x2B
    'z', 'x', 'c', 'v', // 0x2C ~ 0x2F

// 0x30 ~ 0x3F
    [0x30] =
    'b', 'n', 'm',      // 0x30 ~ 0x32
    ',',                // 0x33
    '.',                // 0x34
    ';',                // 0x35
    VK_RSHIFT,          // 0x36
    '*',                // 0x37 keypad *
    VK_LALT,            // 0x38 left Alt (AltGr is E0 38, see extended map)
    ' ',                // 0x39 space
    VK_CAPSLOCK,        // 0x3A
    VK_F1, VK_F2, VK_F3, VK_F4, VK_F5,                 // 0x3B ~ 0x3F

// 0x40 ~ 0x4F
    [0x40] =
    VK_F6, VK_F7, VK_F8, VK_F9, VK_F10,                // 0x40 ~ 0x44
    VK_NUMLOCK,         // 0x45 (Pause/Break comes as E1 1D 45)
    VK_SCROLLLOCK,      // 0x46
    // Keypad. Always navigation for now (no NumLock layer yet).
    VK_HOME,            // 0x47 keypad 7
    VK_ARROW_UP,        // 0x48 keypad 8
    VK_PAGEUP,          // 0x49 keypad 9
    '-',                // 0x4A keypad -
    VK_ARROW_LEFT,      // 0x4B keypad 4
    '5',                // 0x4C keypad 5
    VK_ARROW_RIGHT,     // 0x4D keypad 6
    '+',                // 0x4E keypad +
    VK_END,             // 0x4F keypad 1

// 0x50 ~ 0x5F
    [0x50] =
    VK_ARROW_DOWN,      // 0x50 keypad 2
    VK_PAGEDOWN,        // 0x51 keypad 3
    VK_INSERT,          // 0x52 keypad 0
    VK_DELETE,          // 0x53 keypad .
    VK_PRINTSCREEN,     // 0x54 SysRq
    0,                  // 0x55
    '\\',               // 0x56 backslash (ABNT2 key left of 'z')
    VK_F11,             // 0x57
    VK_F12,             // 0x58
    0, 0,               // 0x59 ~ 0x5A
    // These really come with the E0 prefix. They are kept here for
    // hypervisors that drop the prefix (VirtualBox).
    VK_LWIN,            // 0x5B
    VK_RWIN,            // 0x5C
    VK_APPS,            // 0x5D
    0, 0,               // 0x5E ~ 0x5F

// 0x60 ~ 0x7F: unused, except for the two ABNT2-specific keys.
    [0x73] = '/',       // 0x73 ABNT key: / ?
    [0x7E] = '.',       // 0x7E keypad . (ABNT2 numeric keypad)
};

// ---------------------------------------
// shift_abnt2[]
// Shift layer. Used for typing keys while Shift is held. For letters,
// the broker also uses it when Caps Lock is on (caps XOR shift).
//
// Modifier slots keep the legacy marker symbols (CTL, SHF, ALT, CPS, NUM,
// STP, L). The broker reads modifier keys from map_abnt2[], so these
// entries are not used for decisions.

unsigned char shift_abnt2[ABNT2_CHARMAP_SIZE] = {

// 0x00 ~ 0x0F
    [0x00] =
    0,                  // 0x00
    0x1B,               // 0x01 Escape
    '!',                // 0x02 shift + 1
    '@',                // 0x03 shift + 2
    '#',                // 0x04 shift + 3
    '$',                // 0x05 shift + 4
    '%',                // 0x06 shift + 5
    ABNT2_DIAERESIS,    // 0x07 shift + 6 (dead diaeresis, not composed yet)
    '&',                // 0x08 shift + 7
    '*',                // 0x09 shift + 8
    '(',                // 0x0A shift + 9
    ')',                // 0x0B shift + 0
    '_',                // 0x0C
    '+',                // 0x0D
    VK_BACKSPACE,       // 0x0E
    VK_TAB,             // 0x0F

// 0x10 ~ 0x1F
    [0x10] =
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P',  // 0x10 ~ 0x19
    '`',                // 0x1A grave (dead, not composed yet)
    '{',                // 0x1B
    VK_RETURN,          // 0x1C
    CTL,                // 0x1D
    'A',                // 0x1E
    'S',                // 0x1F

// 0x20 ~ 0x2F
    [0x20] =
    'D', 'F', 'G', 'H', 'J', 'K', 'L',                 // 0x20 ~ 0x26
    ABNT2_CCEDIL_UC,    // 0x27 C-cedilla
    '^',                // 0x28 circumflex (dead, not composed yet)
    '"',                // 0x29
    SHF,                // 0x2A
    '}',                // 0x2B
    'Z', 'X', 'C', 'V', // 0x2C ~ 0x2F

// 0x30 ~ 0x3F
    [0x30] =
    'B', 'N', 'M',      // 0x30 ~ 0x32
    '<',                // 0x33
    '>',                // 0x34
    ':',                // 0x35
    SHF,                // 0x36
    '*',                // 0x37 keypad * (was CTL, which was a bug)
    ALT,                // 0x38
    ' ',                // 0x39 space
    CPS | L,            // 0x3A
    // 0x3B ~ 0x3F: function keys, not used in this layer.

// 0x40 ~ 0x4F
    [0x45] =
    NUM | L,            // 0x45
    STP | L,            // 0x46
    VK_HOME,            // 0x47
    VK_ARROW_UP,        // 0x48
    VK_PAGEUP,          // 0x49
    '-',                // 0x4A
    VK_ARROW_LEFT,      // 0x4B
    '5',                // 0x4C
    VK_ARROW_RIGHT,     // 0x4D
    '+',                // 0x4E
    VK_END,             // 0x4F

// 0x50 ~ 0x5F
    [0x50] =
    VK_ARROW_DOWN,      // 0x50
    VK_PAGEDOWN,        // 0x51
    VK_INSERT,          // 0x52
    VK_DELETE,          // 0x53
    [0x56] = '|',       // 0x56 backslash key, shifted

// 0x60 ~ 0x7F: unused, except for the two ABNT2-specific keys.
    [0x73] = '?',       // 0x73 ABNT key: / ?
    [0x7E] = '.',       // 0x7E keypad .
};

// ------------------------------
// ctl_abnt2[]
// Control layer. Used while Ctrl is held. It overrides the shift/normal
// result for every typing key.
// Maps scancodes to ASCII control characters (0x01 ~ 0x1F).
// Examples: Ctrl+A = SOH, Ctrl+C = ETX, Ctrl+Z = SUB.
// The broker turns several of these into messages (copy, paste, close...).
//
// #bugbug: Ctrl+2 and Ctrl+Space both give ASCII_NUL, so the broker's
// "Control + Space" handler also fires for Ctrl+2.

unsigned char ctl_abnt2[ABNT2_CHARMAP_SIZE] = {

// 0x00 ~ 0x0F
    [0x00] =
    0,                  // 0x00
    0x1B,               // 0x01 Escape
    '!',                // 0x02 ctrl + 1
    ASCII_NUL,          // 0x03 ctrl + 2
    '#',                // 0x04 ctrl + 3
    '$',                // 0x05 ctrl + 4
    '%',                // 0x06 ctrl + 5
    ASCII_RS,           // 0x07 ctrl + 6
    '&',                // 0x08 ctrl + 7
    '*',                // 0x09 ctrl + 8
    '(',                // 0x0A ctrl + 9
    ')',                // 0x0B ctrl + 0
    ASCII_US,           // 0x0C ctrl + -
    '+',                // 0x0D
    VK_BACKSPACE,       // 0x0E (was FS, which was a bug)
    VK_TAB,             // 0x0F (was DEL, which was a bug)

// 0x10 ~ 0x1F
    [0x10] =
    ASCII_DC1,          // 0x10 ^Q
    ASCII_ETB,          // 0x11 ^W
    ASCII_ENQ,          // 0x12 ^E
    ASCII_DC2,          // 0x13 ^R
    ASCII_DC4,          // 0x14 ^T
    ASCII_EM,           // 0x15 ^Y
    ASCII_NAK,          // 0x16 ^U
    ASCII_HT,           // 0x17 ^I
    ASCII_SI,           // 0x18 ^O
    ASCII_DLE,          // 0x19 ^P
    0x1B,               // 0x1A
    ASCII_ESC,          // 0x1B ^[
    '\r',               // 0x1C
    CTL,                // 0x1D
    ASCII_SOH,          // 0x1E ^A
    ASCII_DC3,          // 0x1F ^S

// 0x20 ~ 0x2F
    [0x20] =
    ASCII_EOT,          // 0x20 ^D
    ASCII_ACK,          // 0x21 ^F
    ASCII_BEL,          // 0x22 ^G
    ASCII_BS,           // 0x23 ^H
    ASCII_LF,           // 0x24 ^J
    ASCII_VT,           // 0x25 ^K
    ASCII_FF,           // 0x26 ^L
    ';',                // 0x27
    ASCII_RS,           // 0x28 ^^
    '`',                // 0x29
    SHF,                // 0x2A
    ASCII_GS,           // 0x2B ^]
    ASCII_SUB,          // 0x2C ^Z
    ASCII_CAN,          // 0x2D ^X
    ASCII_ETX,          // 0x2E ^C
    ASCII_SYN,          // 0x2F ^V

// 0x30 ~ 0x3F
    [0x30] =
    ASCII_STX,          // 0x30 ^B
    ASCII_SO,           // 0x31 ^N
    ASCII_CR,           // 0x32 ^M
    '<',                // 0x33
    '>',                // 0x34
    '?',                // 0x35
    SHF,                // 0x36
    '*',                // 0x37
    ALT,                // 0x38
    ASCII_NUL,          // 0x39 ctrl + space
    CPS | L,            // 0x3A
    // 0x3B ~ 0x3F: function keys, not used in this layer.

// 0x40 ~ 0x4F
    [0x45] =
    NUM | L,            // 0x45
    STP | L,            // 0x46

// 0x50 ~ 0x5F
    [0x56] = ASCII_FS,  // 0x56 ^\

// 0x60 ~ 0x7F: unused.
};

// ---------------------------------------
// extended_abnt2[]
// Extended layer. Used when the scancode comes with the E0 prefix.
// Covers the navigation cluster, right-side modifiers and system keys.
// The index is the scancode without the E0 prefix and without bit 7.
//
// #todo: The broker does not forward keypad '/' (E0 35) or Print Screen
// (E0 37) to the applications yet. The fake shift (E0 2A / E0 AA) that
// precedes Print Screen is intentionally left unmapped, so it is ignored.

unsigned char extended_abnt2[ABNT2_CHARMAP_SIZE] = {

// 0x00 ~ 0x2F: unused.

// 0x30 ~ 0x3F
    [0x35] = '/',              // keypad /
    [0x37] = VK_PRINTSCREEN,   // Print Screen
    [0x38] = VK_ALTGR,         // right Alt / AltGr

// 0x1C ~ 0x1D
    [0x1C] = VK_RETURN,        // keypad Enter
    [0x1D] = VK_RCONTROL,      // right Ctrl

// 0x40 ~ 0x4F
    [0x47] = VK_HOME,
    [0x48] = VK_ARROW_UP,
    [0x49] = VK_PAGEUP,
    [0x4B] = VK_ARROW_LEFT,
    [0x4D] = VK_ARROW_RIGHT,
    [0x4F] = VK_END,

// 0x50 ~ 0x5F
    [0x50] = VK_ARROW_DOWN,
    [0x51] = VK_PAGEDOWN,
    [0x52] = VK_INSERT,
    [0x53] = VK_DELETE,
    [0x5B] = VK_LWIN,
    [0x5C] = VK_RWIN,
    [0x5D] = VK_APPS,

// 0x60 ~ 0x7F: unused.
};

// ---------------------------------------
// #todo: What is still missing.
//
// 1) Dead keys (acute, grave, tilde, circumflex, diaeresis).
//    The tables only return the accent character. A small state machine
//    in the broker must compose it with the next letter.
//
// 2) AltGr layer (keymap_altgr is still NULL in the broker).
//    ABNT2 has: 1 -> sup 1, 2 -> sup 2, 3 -> sup 3, 4 -> pound,
//    5 -> cent, 6 -> not sign, = -> section sign, q -> '/', w -> '?',
//    e -> degree sign.
//
// 3) NumLock layer for the keypad.
//    With NumLock on, scancodes 0x47 ~ 0x53 should give:
//      7 8 9 / 4 5 6 / 1 2 3 / 0 .
//    This needs a broker change, because the tables are indexed only by
//    the scancode.
//
// 4) Encoding. The cedilla and the diaeresis use values >= 0x80. They must
//    not collide with any VK_* value (VK_* codes share the same byte).

