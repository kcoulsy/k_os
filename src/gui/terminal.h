/*
 * terminal.h - Terminal emulator window
 *
 * Character grid terminal with color support, running inside a GUI window.
 */

#ifndef TERMINAL_H
#define TERMINAL_H

#include "types.h"
#include "window.h"

/* Terminal dimensions (for a ~1012x740 content area at 8x16 font) */
#define TERM_COLS  126
#define TERM_ROWS  46

/* Initialize the terminal and create its window */
void terminal_init(void);

/* Terminal output functions (used by the display vtable) */
void terminal_putchar(char c, u8 color);
void terminal_print(const char *str, u8 color);
void terminal_print_hex(u32 value, u8 color);
void terminal_print_dec(u32 value, u8 color);
void terminal_clear(void);
int terminal_readline(char *buf, int max_len);

/* Get the terminal window */
window_t *terminal_get_window(void);

#endif
