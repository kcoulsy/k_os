/*
 * vga_text.c - Low-level VGA text mode driver
 *
 * The VGA text buffer is a 80x25 array of 16-bit entries:
 *   Bits 0-7:  ASCII character
 *   Bits 8-11: Foreground color
 *   Bits 12-15: Background color
 *
 * In our higher-half kernel, the VGA buffer is at 0xC00B8000
 * (physical 0xB8000 mapped to virtual 0xC00B8000).
 */

#include "vga_text.h"
#include "port.h"

#define VGA_BUFFER ((volatile u16 *)0xC00B8000)

void vga_init(void) {
    /* Nothing special needed — VGA text mode is set up by BIOS */
}

void vga_putchar_at(char c, u8 color, int col, int row) {
    if (col < 0 || col >= VGA_COLS || row < 0 || row >= VGA_ROWS)
        return;
    int offset = row * VGA_COLS + col;
    VGA_BUFFER[offset] = (u16)c | ((u16)color << 8);
}

void vga_clear(u8 color) {
    u16 blank = ' ' | ((u16)color << 8);
    for (int i = 0; i < VGA_COLS * VGA_ROWS; i++)
        VGA_BUFFER[i] = blank;
}

void vga_scroll(void) {
    /* Move rows 1..24 up to 0..23 */
    for (int i = 0; i < VGA_COLS * (VGA_ROWS - 1); i++)
        VGA_BUFFER[i] = VGA_BUFFER[i + VGA_COLS];
    /* Clear the last row */
    u16 blank = ' ' | ((u16)VGA_COLOR(VGA_LTGRAY, VGA_BLACK) << 8);
    for (int i = VGA_COLS * (VGA_ROWS - 1); i < VGA_COLS * VGA_ROWS; i++)
        VGA_BUFFER[i] = blank;
}

void vga_set_cursor(int col, int row) {
    u16 pos = (u16)(row * VGA_COLS + col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (u8)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (u8)((pos >> 8) & 0xFF));
}

volatile u16 *vga_get_buffer(void) {
    return VGA_BUFFER;
}
