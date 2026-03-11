/*
 * mouse.h - PS/2 mouse driver
 *
 * Handles IRQ12 for the PS/2 auxiliary device (mouse).
 * Parses 3-byte packets and tracks cursor position.
 */

#ifndef MOUSE_H
#define MOUSE_H

#include "types.h"

/* Mouse button flags */
#define MOUSE_LEFT   0x01
#define MOUSE_RIGHT  0x02
#define MOUSE_MIDDLE 0x04

/* Initialize the PS/2 mouse */
void mouse_init(void);

/* Called from irq_handler on IRQ12 */
void mouse_irq(void);

/* Get current mouse position */
int mouse_get_x(void);
int mouse_get_y(void);

/* Get current button state */
u8 mouse_get_buttons(void);

#endif
