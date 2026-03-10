/*
 * vga_text.h - Low-level VGA text mode driver
 *
 * Direct access to the VGA text buffer at 0xC00B8000.
 * This is the backend for the console layer.
 */

#ifndef VGA_TEXT_H
#define VGA_TEXT_H

#include "types.h"

/* VGA color constants */
#define VGA_BLACK       0x0
#define VGA_BLUE        0x1
#define VGA_GREEN       0x2
#define VGA_CYAN        0x3
#define VGA_RED         0x4
#define VGA_MAGENTA     0x5
#define VGA_BROWN       0x6
#define VGA_LTGRAY      0x7
#define VGA_DKGRAY      0x8
#define VGA_LTBLUE      0x9
#define VGA_LTGREEN     0xA
#define VGA_LTCYAN      0xB
#define VGA_LTRED       0xC
#define VGA_LTMAGENTA   0xD
#define VGA_YELLOW      0xE
#define VGA_WHITE       0xF

#define VGA_COLS 80
#define VGA_ROWS 25

/* Make a VGA color byte: foreground | (background << 4) */
#define VGA_COLOR(fg, bg) ((u8)((bg) << 4 | (fg)))

/* Initialize VGA text mode driver */
void vga_init(void);

/* Put a character at (col, row) with given color */
void vga_putchar_at(char c, u8 color, int col, int row);

/* Clear the entire screen with given color */
void vga_clear(u8 color);

/* Scroll the screen up by one line */
void vga_scroll(void);

/* Update the hardware cursor position */
void vga_set_cursor(int col, int row);

/* Get the VGA buffer pointer (for direct access if needed) */
volatile u16 *vga_get_buffer(void);

#endif
