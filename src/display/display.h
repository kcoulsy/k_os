/*
 * display.h - Abstract display interface (vtable dispatch)
 *
 * Provides a unified API for text output/input. At boot, this is wired
 * to the terminal emulator (GUI mode).
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "types.h"

/* Display vtable — function pointers for the active display backend */
typedef struct {
    void (*putchar)(char c, u8 color);
    void (*print)(const char *str, u8 color);
    void (*print_hex)(u32 value, u8 color);
    void (*print_dec)(u32 value, u8 color);
    void (*clear)(void);
    int  (*readline)(char *buf, int max_len);
} display_vtable_t;

/* The active display backend */
extern display_vtable_t display;

/* Convenience macros */
#define display_init()              /* handled separately */
#define display_putchar(c, col)     display.putchar((c), (col))
#define display_puts(s, col)        display.print((s), (col))
#define display_clear()             display.clear()

/* Console-compatible API (used by shell and kernel) */
#define console_init()              /* no-op, terminal_init does setup */
#define console_clear()             display.clear()
#define console_putchar(c, col)     display.putchar((c), (col))
#define console_print(s, col)       display.print((s), (col))
#define console_print_hex(v, col)   display.print_hex((v), (col))
#define console_print_dec(v, col)   display.print_dec((v), (col))
#define console_readline(buf, len)  display.readline((buf), (len))

#endif
