/*
 * keyboard.c - PS/2 Keyboard driver
 *
 * Scancode set 1 lookup table. Each index is a scancode, the value
 * is the ASCII character (0 = unmapped/special key).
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

/* Scancode set 1 -> ASCII (lowercase, no shift).
 * Index = scancode, value = ASCII char (0 = not a printable key). */
static const char scancode_to_ascii[128] = {
    0,   27, '1', '2', '3', '4', '5', '6',   /* 0x00-0x07 */
   '7', '8', '9', '0', '-', '=',  '\b', '\t', /* 0x08-0x0F */
   'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',   /* 0x10-0x17 */
   'o', 'p', '[', ']', '\n',  0,  'a', 's',   /* 0x18-0x1F */
   'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',   /* 0x20-0x27 */
  '\'', '`',  0, '\\', 'z', 'x', 'c', 'v',   /* 0x28-0x2F */
   'b', 'n', 'm', ',', '.', '/',  0,  '*',    /* 0x30-0x37 */
    0,  ' ',  0,   0,   0,   0,   0,   0,     /* 0x38-0x3F (alt,space,caps,F1-F5) */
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
}

void keyboard_irq(void) {
    u8 scancode = inb(KB_DATA_PORT);

    /* Ignore key releases (bit 7 set) */
    if (scancode & 0x80)
        return;

    char c = scancode_to_ascii[scancode];
    if (c == 0)
        return;  /* Unmapped key */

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
