/*
 * display.h - Abstract display interface
 *
 * This header defines the display interface that the kernel and shell use.
 * Currently backed by VGA text mode; will be swapped for a framebuffer
 * driver when GUI support is added.
 *
 * For now, this just re-exports the console API. When a GUI backend is
 * added, this will become a vtable-based dispatch layer.
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "console.h"

/* display_init() and display_clear() are just console_init/console_clear */
#define display_init()          console_init()
#define display_clear()         console_clear()
#define display_putchar(c, col) console_putchar((c), (col))
#define display_puts(s, col)    console_print((s), (col))

#endif
