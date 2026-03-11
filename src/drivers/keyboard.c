/*
 * keyboard.c - PS/2 Keyboard driver
 *
 * Scancode set 1 lookup table with modifier key support.
 * Tracks Shift, Ctrl, Alt, and Caps Lock state.
 *
 * The keyboard controller lives at I/O port 0x60 (data) and
 * 0x64 (status/command). When a key is pressed, the controller
 * puts the scancode in port 0x60 and fires IRQ 1.
 */

#include "keyboard.h"
#include "port.h"

#define KB_DATA_PORT   0x60
#define KB_STATUS_PORT 0x64

/* Ring buffer for typed characters */
#define KB_BUFFER_SIZE 256
static char kb_buffer[KB_BUFFER_SIZE];
static volatile u32 kb_head = 0;  /* write position */
static volatile u32 kb_tail = 0;  /* read position */

/* Modifier key state */
static volatile u8 kb_modifiers = 0;

/* Scancodes for modifier keys (set 1) */
#define SC_LSHIFT     0x2A
#define SC_RSHIFT     0x36
#define SC_CTRL       0x1D
#define SC_ALT        0x38
#define SC_CAPS_LOCK  0x3A

/* Scancode set 1 -> ASCII (lowercase/unshifted).
 * Index = scancode, value = ASCII char (0 = not a printable key). */
static const char scancode_lower[128] = {
    0,   27, '1', '2', '3', '4', '5', '6',   /* 0x00-0x07 */
   '7', '8', '9', '0', '-', '=',  '\b', '\t', /* 0x08-0x0F */
   'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',   /* 0x10-0x17 */
   'o', 'p', '[', ']', '\n',  0,  'a', 's',   /* 0x18-0x1F */
   'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',   /* 0x20-0x27 */
  '\'', '`',  0, '\\', 'z', 'x', 'c', 'v',   /* 0x28-0x2F */
   'b', 'n', 'm', ',', '.', '/',  0,  '*',    /* 0x30-0x37 */
    0,  ' ',  0,   0,   0,   0,   0,   0,     /* 0x38-0x3F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x40-0x47 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x48-0x4F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x50-0x57 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x58-0x5F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x60-0x67 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x68-0x6F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x70-0x77 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x78-0x7F */
};

/* Scancode set 1 -> ASCII (shifted).
 * Only differs for keys that have a shifted variant. */
static const char scancode_upper[128] = {
    0,   27, '!', '@', '#', '$', '%', '^',   /* 0x00-0x07 */
   '&', '*', '(', ')', '_', '+',  '\b', '\t', /* 0x08-0x0F */
   'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',   /* 0x10-0x17 */
   'O', 'P', '{', '}', '\n',  0,  'A', 'S',   /* 0x18-0x1F */
   'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',   /* 0x20-0x27 */
   '"', '~',  0,  '|', 'Z', 'X', 'C', 'V',   /* 0x28-0x2F */
   'B', 'N', 'M', '<', '>', '?',  0,  '*',    /* 0x30-0x37 */
    0,  ' ',  0,   0,   0,   0,   0,   0,     /* 0x38-0x3F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x40-0x47 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x48-0x4F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x50-0x57 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x58-0x5F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x60-0x67 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x68-0x6F */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x70-0x77 */
    0,   0,   0,   0,   0,   0,   0,   0,     /* 0x78-0x7F */
};

void keyboard_init(void) {
    /* Drain any pending data in the keyboard buffer */
    while (inb(KB_STATUS_PORT) & 0x01) {
        inb(KB_DATA_PORT);
    }
    kb_modifiers = 0;
}

void keyboard_irq(void) {
    u8 scancode = inb(KB_DATA_PORT);
    u8 released = scancode & 0x80;
    u8 key = scancode & 0x7F;  /* strip release bit */

    /* Update modifier state on both press and release */
    switch (key) {
    case SC_LSHIFT:
    case SC_RSHIFT:
        if (released)
            kb_modifiers &= ~KB_MOD_SHIFT;
        else
            kb_modifiers |= KB_MOD_SHIFT;
        return;
    case SC_CTRL:
        if (released)
            kb_modifiers &= ~KB_MOD_CTRL;
        else
            kb_modifiers |= KB_MOD_CTRL;
        return;
    case SC_ALT:
        if (released)
            kb_modifiers &= ~KB_MOD_ALT;
        else
            kb_modifiers |= KB_MOD_ALT;
        return;
    case SC_CAPS_LOCK:
        if (!released)
            kb_modifiers ^= KB_MOD_CAPS;
        return;
    }

    /* Only process key presses from here */
    if (released)
        return;

    /* Determine if we should use the shifted table.
     * For letters: Shift XOR CapsLock gives uppercase.
     * For symbols: only Shift matters (CapsLock doesn't affect them). */
    char c;
    int shift = (kb_modifiers & KB_MOD_SHIFT) != 0;
    int caps  = (kb_modifiers & KB_MOD_CAPS) != 0;

    char lower = scancode_lower[key];
    if (lower == 0)
        return;  /* Unmapped key */

    int is_letter = (lower >= 'a' && lower <= 'z');
    int use_upper = is_letter ? (shift ^ caps) : shift;

    c = use_upper ? scancode_upper[key] : lower;

    /* Ctrl+letter -> ASCII control code (0x01-0x1A) */
    if ((kb_modifiers & KB_MOD_CTRL) && is_letter) {
        c = (char)(lower - 'a' + 1);
    }

    /* Push into ring buffer */
    u32 next = (kb_head + 1) % KB_BUFFER_SIZE;
    if (next != kb_tail) {  /* Drop if buffer full */
        kb_buffer[kb_head] = c;
        kb_head = next;
    }
}

char keyboard_getchar(void) {
    if (kb_head == kb_tail)
        return 0;  /* Buffer empty */

    char c = kb_buffer[kb_tail];
    kb_tail = (kb_tail + 1) % KB_BUFFER_SIZE;
    return c;
}

u32 keyboard_has_key(void) {
    return kb_head != kb_tail;
}

u8 keyboard_get_modifiers(void) {
    return kb_modifiers;
}
