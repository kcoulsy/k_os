/*
 * calculator.c - Simple calculator application
 *
 * A basic 4-function calculator with a button grid rendered
 * inside a GUI window. Demonstrates the winsrv API.
 */

#include "calculator.h"
#include "winsrv.h"
#include "window.h"
#include "framebuffer.h"
#include "font.h"
#include "string.h"

/* Layout constants */
#define CALC_COLS    4
#define CALC_ROWS    5
#define BTN_W        48
#define BTN_H        32
#define BTN_PAD      4
#define DISPLAY_H    36
#define DISPLAY_PAD  4

#define CALC_W  (CALC_COLS * BTN_W + (CALC_COLS + 1) * BTN_PAD)
#define CALC_H  (DISPLAY_PAD + DISPLAY_H + BTN_PAD + CALC_ROWS * (BTN_H + BTN_PAD))

/* Colors */
#define COL_BG          fb_rgb(0x2A, 0x2A, 0x3A)
#define COL_DISPLAY_BG  fb_rgb(0x1A, 0x1A, 0x2A)
#define COL_DISPLAY_FG  fb_rgb(0x00, 0xFF, 0x88)
#define COL_BTN_NUM     fb_rgb(0x3A, 0x3A, 0x50)
#define COL_BTN_OP      fb_rgb(0x50, 0x40, 0x30)
#define COL_BTN_EQ      fb_rgb(0x30, 0x60, 0x40)
#define COL_BTN_CLR     fb_rgb(0x60, 0x30, 0x30)
#define COL_BTN_TEXT    fb_rgb(0xFF, 0xFF, 0xFF)
#define COL_BTN_BORDER  fb_rgb(0x55, 0x55, 0x70)

/* Button labels (row-major) */
static const char *btn_labels[CALC_ROWS][CALC_COLS] = {
    { "C",  "(", ")", "/" },
    { "7",  "8", "9", "*" },
    { "4",  "5", "6", "-" },
    { "1",  "2", "3", "+" },
    { "0",  ".", "B", "=" },
};

/* Calculator state */
static char display_buf[20];
static int display_len;
static s32 accumulator;
static s32 operand;
static char pending_op;
static int start_new;

static win_handle_t calc_handle = WIN_HANDLE_INVALID;
static window_t *calc_win = NULL;

static void calc_reset(void) {
    display_buf[0] = '0';
    display_buf[1] = '\0';
    display_len = 1;
    accumulator = 0;
    operand = 0;
    pending_op = 0;
    start_new = 1;
}

static void display_set_number(s32 val) {
    if (val < 0) {
        display_buf[0] = '-';
        val = -val;
        /* Convert positive part */
        char tmp[16];
        int i = 0;
        if (val == 0) tmp[i++] = '0';
        while (val > 0) {
            tmp[i++] = '0' + (val % 10);
            val /= 10;
        }
        for (int j = 0; j < i; j++)
            display_buf[1 + j] = tmp[i - 1 - j];
        display_buf[1 + i] = '\0';
        display_len = 1 + i;
    } else {
        char tmp[16];
        int i = 0;
        if (val == 0) tmp[i++] = '0';
        while (val > 0) {
            tmp[i++] = '0' + (val % 10);
            val /= 10;
        }
        for (int j = 0; j < i; j++)
            display_buf[j] = tmp[i - 1 - j];
        display_buf[i] = '\0';
        display_len = i;
    }
}

static s32 parse_display(void) {
    s32 val = 0;
    int neg = 0;
    int i = 0;
    if (display_buf[0] == '-') { neg = 1; i = 1; }
    for (; display_buf[i]; i++)
        val = val * 10 + (display_buf[i] - '0');
    return neg ? -val : val;
}

static void do_operation(void) {
    s32 b = parse_display();
    switch (pending_op) {
        case '+': accumulator += b; break;
        case '-': accumulator -= b; break;
        case '*': accumulator *= b; break;
        case '/': accumulator = (b != 0) ? accumulator / b : 0; break;
        default: accumulator = b; break;
    }
    display_set_number(accumulator);
    start_new = 1;
}

static u32 btn_color(const char *label) {
    char c = label[0];
    if (c == 'C') return COL_BTN_CLR;
    if (c == '=') return COL_BTN_EQ;
    if (c == '+' || c == '-' || c == '*' || c == '/' || c == '(' || c == ')') return COL_BTN_OP;
    return COL_BTN_NUM;
}

static void calc_on_paint(window_t *win) {
    u32 *buf = win->backbuffer;
    u32 pitch = win->buf_pitch;
    int cw = win->content_w;
    int ch = win->content_h;

    /* Background */
    for (int y = 0; y < ch; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        for (int x = 0; x < cw; x++)
            row[x] = COL_BG;
    }

    /* Display area */
    int dx = DISPLAY_PAD;
    int dy = DISPLAY_PAD;
    int dw = cw - 2 * DISPLAY_PAD;
    int dh = DISPLAY_H;
    for (int y = dy; y < dy + dh; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        for (int x = dx; x < dx + dw; x++)
            row[x] = COL_DISPLAY_BG;
    }

    /* Display text (right-aligned) */
    int text_x = dx + dw - (display_len * FONT_WIDTH) - 8;
    if (text_x < dx + 4) text_x = dx + 4;
    font_draw_string(buf, pitch, text_x, dy + (dh - FONT_HEIGHT) / 2,
                    display_buf, COL_DISPLAY_FG, COL_DISPLAY_BG);

    /* Buttons */
    int by_start = DISPLAY_PAD + DISPLAY_H + BTN_PAD;
    for (int r = 0; r < CALC_ROWS; r++) {
        for (int c = 0; c < CALC_COLS; c++) {
            int bx = BTN_PAD + c * (BTN_W + BTN_PAD);
            int by = by_start + r * (BTN_H + BTN_PAD);
            u32 bg = btn_color(btn_labels[r][c]);

            /* Draw button with border */
            for (int y = by; y < by + BTN_H; y++) {
                u32 *row = (u32 *)((u8 *)buf + y * pitch);
                for (int x = bx; x < bx + BTN_W; x++) {
                    if (y == by || y == by + BTN_H - 1 || x == bx || x == bx + BTN_W - 1)
                        row[x] = COL_BTN_BORDER;
                    else
                        row[x] = bg;
                }
            }

            /* Button label (centered) */
            const char *label = btn_labels[r][c];
            int lw = strlen(label) * FONT_WIDTH;
            int lx = bx + (BTN_W - lw) / 2;
            int ly = by + (BTN_H - FONT_HEIGHT) / 2;
            font_draw_string(buf, pitch, lx, ly, label, COL_BTN_TEXT, bg);
        }
    }
}

static void handle_button(const char *label) {
    char c = label[0];

    if (c == 'C') {
        calc_reset();
        return;
    }

    if (c == 'B') {
        /* Backspace */
        if (display_len > 1) {
            display_len--;
            display_buf[display_len] = '\0';
        } else {
            display_buf[0] = '0';
            display_buf[1] = '\0';
            display_len = 1;
        }
        return;
    }

    if (c == '=') {
        do_operation();
        pending_op = 0;
        return;
    }

    if (c == '+' || c == '-' || c == '*' || c == '/') {
        if (pending_op)
            do_operation();
        else
            accumulator = parse_display();
        pending_op = c;
        start_new = 1;
        return;
    }

    /* Digit or dot */
    if (c >= '0' && c <= '9') {
        if (start_new) {
            display_buf[0] = c;
            display_buf[1] = '\0';
            display_len = 1;
            start_new = 0;
        } else {
            if (display_len < 18) {
                display_buf[display_len++] = c;
                display_buf[display_len] = '\0';
            }
        }
    }
}

static void calc_on_mouse(window_t *win, int x, int y, u8 buttons) {
    (void)win;
    if (!(buttons & 0x01)) return;

    int by_start = DISPLAY_PAD + DISPLAY_H + BTN_PAD;

    for (int r = 0; r < CALC_ROWS; r++) {
        for (int c = 0; c < CALC_COLS; c++) {
            int bx = BTN_PAD + c * (BTN_W + BTN_PAD);
            int by = by_start + r * (BTN_H + BTN_PAD);

            if (x >= bx && x < bx + BTN_W && y >= by && y < by + BTN_H) {
                handle_button(btn_labels[r][c]);
                return;
            }
        }
    }
}

static void calc_on_key(window_t *win, char key, u8 modifiers) {
    (void)win;
    (void)modifiers;

    if (key >= '0' && key <= '9') {
        char label[2] = { key, '\0' };
        handle_button(label);
    } else if (key == '+' || key == '-' || key == '*' || key == '/') {
        char label[2] = { key, '\0' };
        handle_button(label);
    } else if (key == '\n' || key == '=') {
        handle_button("=");
    } else if (key == '\b') {
        handle_button("B");
    } else if (key == 'c' || key == 'C') {
        handle_button("C");
    }
}

void calculator_open(void) {
    /* Don't open multiple calculators */
    if (calc_handle != WIN_HANDLE_INVALID) {
        winsrv_focus(calc_handle);
        return;
    }

    calc_reset();

    int win_w = CALC_W + 2 * WM_BORDER_WIDTH;
    int win_h = CALC_H + WM_TITLE_HEIGHT + WM_BORDER_WIDTH;
    calc_handle = winsrv_create(0, "Calculator", 200, 100, win_w, win_h);
    if (calc_handle == WIN_HANDLE_INVALID) return;

    calc_win = winsrv_get_window(calc_handle);
    if (calc_win) {
        calc_win->on_paint = calc_on_paint;
        calc_win->on_mouse = calc_on_mouse;
        calc_win->on_key = calc_on_key;
    }
}
