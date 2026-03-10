/*
 * keyboard.h - PS/2 Keyboard driver
 *
 * The keyboard controller sends scancodes on IRQ 1.
 * We translate scancodes to ASCII and store them in a ring buffer.
 * Other parts of the kernel can read keys from the buffer.
 *
 * We handle scancode set 1 (the default on PC/QEMU):
 *   - Key press:   scancode < 0x80
 *   - Key release: scancode >= 0x80 (press code + 0x80)
 *   - We only care about key presses for now
 */

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "types.h"

/* Initialize the keyboard driver */
void keyboard_init(void);

/* Called from irq_handler on IRQ 1 */
void keyboard_irq(void);

/* Read a key from the buffer. Returns 0 if no key is available. */
char keyboard_getchar(void);

/* Check if a key is available without consuming it */
u32 keyboard_has_key(void);

#endif
