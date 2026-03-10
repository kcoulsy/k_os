/*
 * console.c - High-level text console
 *
 * Tracks cursor position, handles newlines, scrolling, and backspace.
 * Uses the VGA text driver as its backend.
 */

#include "console.h"
#include "vga_text.h"
#include "keyboard.h"

static int cursor_col = 0;
static int cursor_row = 0;
static u8 default_color;

void console_init(void) {
    default_color = VGA_COLOR(VGA_LTGRAY, VGA_BLACK);
    vga_init();
    console_clear();
}

void console_clear(void) {
    vga_clear(VGA_COLOR(VGA_LTGRAY, VGA_BLACK));
    cursor_col = 0;
    cursor_row = 0;
    vga_set_cursor(0, 0);
}

static void advance_cursor(void) {
    cursor_col++;
    if (cursor_col >= VGA_COLS) {
        cursor_col = 0;
        cursor_row++;
    }
    if (cursor_row >= VGA_ROWS) {
        vga_scroll();
        cursor_row = VGA_ROWS - 1;
    }
}

void console_putchar(char c, u8 color) {
    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
        if (cursor_row >= VGA_ROWS) {
            vga_scroll();
            cursor_row = VGA_ROWS - 1;
        }
    } else if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
            vga_putchar_at(' ', color, cursor_col, cursor_row);
        }
    } else if (c == '\t') {
        /* Tab to next 8-column boundary */
        int target = (cursor_col + 8) & ~7;
        if (target > VGA_COLS) target = VGA_COLS;
        while (cursor_col < target) {
            vga_putchar_at(' ', color, cursor_col, cursor_row);
            advance_cursor();
        }
        vga_set_cursor(cursor_col, cursor_row);
        return;
    } else {
        vga_putchar_at(c, color, cursor_col, cursor_row);
        advance_cursor();
    }
    vga_set_cursor(cursor_col, cursor_row);
}

void console_print(const char *str, u8 color) {
    while (*str)
        console_putchar(*str++, color);
}

void console_print_hex(u32 value, u8 color) {
    const char *hex = "0123456789ABCDEF";
    char buf[11];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 7; i >= 0; i--)
        buf[2 + (7 - i)] = hex[(value >> (i * 4)) & 0xF];
    buf[10] = '\0';
    console_print(buf, color);
}

void console_print_dec(u32 value, u8 color) {
    if (value == 0) {
        console_putchar('0', color);
        return;
    }
    char buf[11];
    int i = 10;
    buf[i] = '\0';
    while (value > 0) {
        buf[--i] = '0' + (value % 10);
        value /= 10;
    }
    console_print(&buf[i], color);
}

int console_readline(char *buf, int max_len) {
    int pos = 0;
    u8 color = VGA_COLOR(VGA_WHITE, VGA_BLACK);

    while (pos < max_len - 1) {
        char c = keyboard_getchar();
        if (c == 0) {
            /* No key available — yield CPU and try again */
            __asm__ volatile("hlt");
            continue;
        }

        if (c == '\n') {
            console_putchar('\n', color);
            break;
        }

        if (c == '\b') {
            if (pos > 0) {
                pos--;
                console_putchar('\b', color);
            }
            continue;
        }

        /* Printable character */
        buf[pos++] = c;
        console_putchar(c, color);
    }

    buf[pos] = '\0';
    return pos;
}
