/*
 * console.h - High-level text console
 *
 * Provides text output with scrolling, cursor tracking, and line input.
 * Built on top of the VGA text driver (swappable for future GUI).
 */

#ifndef CONSOLE_H
#define CONSOLE_H

#include "types.h"

/* Initialize the console */
void console_init(void);

/* Clear the screen */
void console_clear(void);

/* Print a string with given VGA color */
void console_print(const char *str, u8 color);

/* Print a single character with given VGA color */
void console_putchar(char c, u8 color);

/* Print a 32-bit value in hex (e.g., 0x0012ABCD) */
void console_print_hex(u32 value, u8 color);

/* Print a 32-bit value in decimal */
void console_print_dec(u32 value, u8 color);

/* Read a line of input from the keyboard.
 * Blocks until Enter is pressed.
 * Returns the number of characters read (not counting null terminator). */
int console_readline(char *buf, int max_len);

#endif
