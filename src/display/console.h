/*
 * console.h - High-level text console (VGA text mode backend)
 *
 * These functions provide the VGA text mode implementation.
 * In GUI mode, display.h redirects console_* calls through the
 * display vtable instead. Do not include both console.h and display.h
 * in the same translation unit.
 */

#ifndef CONSOLE_H
#define CONSOLE_H

#include "types.h"

/* Only declare these if display.h hasn't already defined them as macros */
#ifndef console_print

void console_init(void);
void console_clear(void);
void console_print(const char *str, u8 color);
void console_putchar(char c, u8 color);
void console_print_hex(u32 value, u8 color);
void console_print_dec(u32 value, u8 color);
int console_readline(char *buf, int max_len);

#endif

#endif
