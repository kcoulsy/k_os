/*
 * terminal.c - Terminal emulator window
 *
 * Implements a character grid terminal inside a GUI window.
 * Supports colored text output and keyboard input.
 */

#include "terminal.h"
#include "window.h"
#include "desktop.h"
#include "framebuffer.h"
#include "font.h"
#include "event.h"
#include "keyboard.h"
#include "mouse.h"
#include "timer.h"
#include "string.h"

/* Terminal character cell */
typedef struct {
    char ch;
    u32 fg;
    u32 bg;
} term_cell_t;

/* Terminal state */
static term_cell_t grid[TERM_ROWS][TERM_COLS];
static int cursor_col = 0;
static int cursor_row = 0;
static window_t *term_window = NULL;

/* Input ring buffer (keyboard -> terminal) */
#define TERM_INPUT_SIZE 256
static char term_input[TERM_INPUT_SIZE];
static volatile u32 term_in_head = 0;
static volatile u32 term_in_tail = 0;

/* Color mapping: VGA 4-bit color -> 32-bit RGB */
static const u32 vga_to_rgb[16] = {
    0x000000,  /* 0: BLACK */
    0x0000AA,  /* 1: BLUE */
    0x00AA00,  /* 2: GREEN */
    0x00AAAA,  /* 3: CYAN */
    0xAA0000,  /* 4: RED */
    0xAA00AA,  /* 5: MAGENTA */
    0xAA5500,  /* 6: BROWN */
    0xAAAAAA,  /* 7: LTGRAY */
    0x555555,  /* 8: DKGRAY */
    0x5555FF,  /* 9: LTBLUE */
    0x55FF55,  /* A: LTGREEN */
    0x55FFFF,  /* B: LTCYAN */
    0xFF5555,  /* C: LTRED */
    0xFF55FF,  /* D: LTMAGENTA */
    0xFFFF55,  /* E: YELLOW */
    0xFFFFFF,  /* F: WHITE */
};

/* Convert VGA color byte to fg/bg RGB */
static u32 vga_fg(u8 color) { return vga_to_rgb[color & 0x0F]; }
static u32 vga_bg(u8 color) { return vga_to_rgb[(color >> 4) & 0x0F]; }

/* Keyboard callback from window manager */
static void term_on_key(window_t *win, char key, u8 modifiers) {
    (void)win;
    (void)modifiers;
    u32 next = (term_in_head + 1) % TERM_INPUT_SIZE;
    if (next != term_in_tail) {
        term_input[term_in_head] = key;
        term_in_head = next;
    }
}

/* Paint callback: render character grid to window backbuffer */
static void term_on_paint(window_t *win) {
    u32 *buf = win->backbuffer;
    u32 pitch = win->buf_pitch;

    for (int row = 0; row < TERM_ROWS; row++) {
        for (int col = 0; col < TERM_COLS; col++) {
            term_cell_t *cell = &grid[row][col];
            font_draw_char(buf, pitch, col * FONT_WIDTH, row * FONT_HEIGHT,
                          cell->ch, cell->fg, cell->bg);
        }
    }
}

/* Scroll the terminal up by one line */
static void term_scroll(void) {
    for (int row = 0; row < TERM_ROWS - 1; row++) {
        memcpy(grid[row], grid[row + 1], sizeof(term_cell_t) * TERM_COLS);
    }
    /* Clear last row */
    for (int col = 0; col < TERM_COLS; col++) {
        grid[TERM_ROWS - 1][col].ch = ' ';
        grid[TERM_ROWS - 1][col].fg = vga_to_rgb[0x7];
        grid[TERM_ROWS - 1][col].bg = vga_to_rgb[0x0];
    }
}

void terminal_init(void) {
    /* Clear grid */
    for (int row = 0; row < TERM_ROWS; row++) {
        for (int col = 0; col < TERM_COLS; col++) {
            grid[row][col].ch = ' ';
            grid[row][col].fg = vga_to_rgb[0x7];
            grid[row][col].bg = vga_to_rgb[0x0];
        }
    }
    cursor_col = 0;
    cursor_row = 0;

    /* Create terminal window */
    int win_w = TERM_COLS * FONT_WIDTH + 2 * WM_BORDER_WIDTH;
    int win_h = TERM_ROWS * FONT_HEIGHT + WM_TITLE_HEIGHT + WM_BORDER_WIDTH;
    term_window = wm_create_window("Terminal", 4, 4, win_w, win_h);
    if (term_window) {
        term_window->on_key = term_on_key;
        term_window->on_paint = term_on_paint;
    }
}

void terminal_putchar(char c, u8 color) {
    u32 fg = vga_fg(color);
    u32 bg = vga_bg(color);

    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
            grid[cursor_row][cursor_col].ch = ' ';
            grid[cursor_row][cursor_col].fg = fg;
            grid[cursor_row][cursor_col].bg = bg;
        }
    } else if (c == '\t') {
        int target = (cursor_col + 8) & ~7;
        if (target > TERM_COLS) target = TERM_COLS;
        while (cursor_col < target) {
            grid[cursor_row][cursor_col].ch = ' ';
            grid[cursor_row][cursor_col].fg = fg;
            grid[cursor_row][cursor_col].bg = bg;
            cursor_col++;
        }
    } else {
        if (cursor_col >= TERM_COLS) {
            cursor_col = 0;
            cursor_row++;
        }
        if (cursor_row >= TERM_ROWS) {
            term_scroll();
            cursor_row = TERM_ROWS - 1;
        }
        grid[cursor_row][cursor_col].ch = c;
        grid[cursor_row][cursor_col].fg = fg;
        grid[cursor_row][cursor_col].bg = bg;
        cursor_col++;
    }

    if (cursor_row >= TERM_ROWS) {
        term_scroll();
        cursor_row = TERM_ROWS - 1;
    }
}

void terminal_print(const char *str, u8 color) {
    while (*str)
        terminal_putchar(*str++, color);
}

void terminal_print_hex(u32 value, u8 color) {
    const char *hex = "0123456789ABCDEF";
    char buf[11];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 7; i >= 0; i--)
        buf[2 + (7 - i)] = hex[(value >> (i * 4)) & 0xF];
    buf[10] = '\0';
    terminal_print(buf, color);
}

void terminal_print_dec(u32 value, u8 color) {
    if (value == 0) {
        terminal_putchar('0', color);
        return;
    }
    char buf[11];
    int i = 10;
    buf[i] = '\0';
    while (value > 0) {
        buf[--i] = '0' + (value % 10);
        value /= 10;
    }
    terminal_print(&buf[i], color);
}

void terminal_clear(void) {
    for (int row = 0; row < TERM_ROWS; row++) {
        for (int col = 0; col < TERM_COLS; col++) {
            grid[row][col].ch = ' ';
            grid[row][col].fg = vga_to_rgb[0x7];
            grid[row][col].bg = vga_to_rgb[0x0];
        }
    }
    cursor_col = 0;
    cursor_row = 0;
}

int terminal_readline(char *buf, int max_len) {
    int pos = 0;
    u8 color = 0x0F;  /* white on black */

    while (pos < max_len - 1) {
        /* Process GUI events while waiting for input */
        u32 now = timer_get_ticks();
        static u32 last_frame = 0;

        /* Render a frame if enough time has passed */
        if (now - last_frame >= 3) {
            last_frame = now;

            /* Poll mouse into event queue */
            static int last_mx = -1, last_my = -1;
            static u8 last_btns = 0;
            int mx = mouse_get_x();
            int my = mouse_get_y();
            u8 btns = mouse_get_buttons();

            if (mx != last_mx || my != last_my) {
                event_t evt;
                evt.type = EVT_MOUSE_MOVE;
                evt.mouse.x = mx;
                evt.mouse.y = my;
                evt.mouse.buttons = btns;
                event_push(&evt);
                last_mx = mx;
                last_my = my;
            }
            if (btns != last_btns) {
                event_t evt;
                evt.type = EVT_MOUSE_BUTTON;
                evt.mouse.x = mx;
                evt.mouse.y = my;
                evt.mouse.buttons = btns;
                event_push(&evt);
                last_btns = btns;
            }

            /* Dispatch non-keyboard events to WM */
            event_t evt;
            while (event_pop(&evt)) {
                if (evt.type != EVT_KEY_PRESS)
                    wm_handle_event(&evt);
            }

            /* Compose and swap */
            fb_fill_rect(0, 0, FB_WIDTH, FB_HEIGHT, fb_rgb(0x20, 0x40, 0x60));
            wm_compose();

            /* Draw cursor */
            {
                int cmx = mouse_get_x();
                int cmy = mouse_get_y();
                u32 *fb = fb_get_backbuffer();
                u32 pitch = fb_get_pitch();
                /* Simple 2x2 white cursor dot */
                for (int dy = 0; dy < 12; dy++) {
                    int sy = cmy + dy;
                    if (sy >= FB_HEIGHT) break;
                    u32 *dst = (u32 *)((u8 *)fb + sy * pitch);
                    for (int dx = 0; dx < 8; dx++) {
                        int sx = cmx + dx;
                        if (sx >= FB_WIDTH) break;
                        /* Arrow shape */
                        if (dx <= dy && dy < 12) {
                            if (dx == 0 || dx == dy || dy == 11)
                                dst[sx] = fb_rgb(0, 0, 0);
                            else
                                dst[sx] = fb_rgb(255, 255, 255);
                        }
                    }
                }
            }

            fb_swap();
        }

        /* Check terminal input buffer */
        if (term_in_head != term_in_tail) {
            char c = term_input[term_in_tail];
            term_in_tail = (term_in_tail + 1) % TERM_INPUT_SIZE;

            if (c == '\n') {
                terminal_putchar('\n', color);
                break;
            }
            if (c == '\b') {
                if (pos > 0) {
                    pos--;
                    terminal_putchar('\b', color);
                }
                continue;
            }
            /* Printable character */
            buf[pos++] = c;
            terminal_putchar(c, color);
        } else {
            __asm__ volatile("hlt");
        }
    }

    buf[pos] = '\0';
    return pos;
}

window_t *terminal_get_window(void) {
    return term_window;
}
