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
 *
 * Modifier keys (Shift, Ctrl, Alt) are tracked as state flags.
 * Ctrl+letter produces ASCII control codes (0x01-0x1A).
 * Shift toggles uppercase letters and shifted symbol variants.
 */

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "types.h"

/* Modifier key flags (bitfield) */
#define KB_MOD_SHIFT  0x01
#define KB_MOD_CTRL   0x02
#define KB_MOD_ALT    0x04
#define KB_MOD_CAPS   0x08

/* Initialize the keyboard driver */
void keyboard_init(void);

/* Called from irq_handler on IRQ 1 */
void keyboard_irq(void);

/* Read a key from the buffer. Returns 0 if no key is available. */
char keyboard_getchar(void);

/* Check if a key is available without consuming it */
u32 keyboard_has_key(void);

/* Return current modifier flags (KB_MOD_*) */
u8 keyboard_get_modifiers(void);

#endif
