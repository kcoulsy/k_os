/*
 * desktop_shell.c - Desktop shell (taskbar)
 *
 * Creates a taskbar at the bottom of the screen that shows
 * all open windows. Clicking a taskbar button focuses that window.
 */

#include "desktop_shell.h"
#include "winsrv.h"
#include "window.h"
#include "framebuffer.h"
#include "font.h"
#include "mouse.h"
#include "string.h"

/* Taskbar dimensions */
#define TASKBAR_HEIGHT  28

/* Colors */
#define COL_TASKBAR_BG      fb_rgb(0x1A, 0x1A, 0x2E)
#define COL_TASKBAR_BTN     fb_rgb(0x30, 0x30, 0x50)
#define COL_TASKBAR_BTN_ACT fb_rgb(0x40, 0x60, 0x90)
#define COL_TASKBAR_TEXT    fb_rgb(0xE0, 0xE0, 0xE0)
#define COL_TASKBAR_BORDER  fb_rgb(0x50, 0x50, 0x70)

/* Taskbar state */
static win_handle_t taskbar_handle = WIN_HANDLE_INVALID;
static window_t *taskbar_win = NULL;

/* Cached window list for click handling */
#define MAX_TASKBAR_ITEMS 12
static win_info_t taskbar_items[MAX_TASKBAR_ITEMS];
static int taskbar_item_count = 0;

/* Button geometry (computed during paint) */
#define BTN_WIDTH   140
#define BTN_HEIGHT  22
#define BTN_MARGIN  4
#define BTN_START_X 4
#define BTN_Y       3

/* Draw a filled rounded-ish button */
static void draw_button(u32 *buf, u32 pitch, int x, int y, int w, int h,
                        u32 bg, u32 border) {
    /* Fill */
    for (int dy = 0; dy < h; dy++) {
        u32 *row = (u32 *)((u8 *)buf + (y + dy) * pitch);
        for (int dx = 0; dx < w; dx++) {
            if (dy == 0 || dy == h - 1 || dx == 0 || dx == w - 1)
                row[x + dx] = border;
            else
                row[x + dx] = bg;
        }
    }
}

static void taskbar_on_paint(window_t *win) {
    u32 *buf = win->backbuffer;
    u32 pitch = win->buf_pitch;
    int w = win->content_w;
    int h = win->content_h;

    /* Clear taskbar background */
    for (int y = 0; y < h; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        for (int x = 0; x < w; x++) {
            row[x] = COL_TASKBAR_BG;
        }
    }

    /* Top border line */
    {
        u32 *row = (u32 *)((u8 *)buf);
        for (int x = 0; x < w; x++)
            row[x] = COL_TASKBAR_BORDER;
    }

    /* Get current window list */
    taskbar_item_count = winsrv_list(taskbar_items, MAX_TASKBAR_ITEMS);

    /* Draw a button for each window */
    int bx = BTN_START_X;
    for (int i = 0; i < taskbar_item_count; i++) {
        int bw = BTN_WIDTH;
        /* Don't overflow the taskbar */
        if (bx + bw > w - BTN_MARGIN) break;

        u32 bg = taskbar_items[i].focused ? COL_TASKBAR_BTN_ACT : COL_TASKBAR_BTN;
        draw_button(buf, pitch, bx, BTN_Y, bw, BTN_HEIGHT, bg, COL_TASKBAR_BORDER);

        /* Truncate title to fit in button */
        char label[18];
        int max_chars = (bw - 12) / FONT_WIDTH;
        if (max_chars > 17) max_chars = 17;
        strncpy(label, taskbar_items[i].title, max_chars);
        label[max_chars] = '\0';

        font_draw_string(buf, pitch, bx + 6, BTN_Y + 3,
                        label, COL_TASKBAR_TEXT, bg);

        bx += bw + BTN_MARGIN;
    }
}

static void taskbar_on_mouse(window_t *win, int x, int y, u8 buttons) {
    (void)win;

    /* Only handle left click */
    if (!(buttons & 0x01)) return;

    /* Check which button was clicked */
    if (y < BTN_Y || y >= BTN_Y + BTN_HEIGHT) return;

    int bx = BTN_START_X;
    for (int i = 0; i < taskbar_item_count; i++) {
        if (x >= bx && x < bx + BTN_WIDTH) {
            window_t *target = winsrv_get_window(taskbar_items[i].handle);
            if (target && target->minimized) {
                /* Restore minimized window */
                wm_unminimize_window(target);
            } else if (taskbar_items[i].focused) {
                /* Already focused - minimize it */
                if (target) wm_minimize_window(target);
            } else {
                /* Focus this window */
                winsrv_focus(taskbar_items[i].handle);
            }
            return;
        }
        bx += BTN_WIDTH + BTN_MARGIN;
    }
}

void desktop_shell_init(void) {
    /* Create taskbar as a decoration-free window at the bottom of the screen */
    int tb_y = FB_HEIGHT - TASKBAR_HEIGHT;
    taskbar_handle = winsrv_create_nodecor(0, "Taskbar",
                                           0, tb_y, FB_WIDTH, TASKBAR_HEIGHT,
                                           WIN_FLAG_TASKBAR);
    if (taskbar_handle != WIN_HANDLE_INVALID) {
        taskbar_win = winsrv_get_window(taskbar_handle);
        if (taskbar_win) {
            taskbar_win->on_paint = taskbar_on_paint;
            taskbar_win->on_mouse = taskbar_on_mouse;
        }
    }
}

void desktop_shell_update(void) {
    /* Ensure taskbar is drawn last (top of z-order) without stealing focus */
    if (taskbar_win && taskbar_win->visible) {
        int num = wm_get_window_count();
        window_t **z = wm_get_z_order();
        if (num > 0 && z[num - 1] != taskbar_win) {
            /* Find taskbar in z-order and move it to the end */
            int idx = -1;
            for (int i = 0; i < num; i++) {
                if (z[i] == taskbar_win) { idx = i; break; }
            }
            if (idx >= 0) {
                for (int i = idx; i < num - 1; i++)
                    z[i] = z[i + 1];
                z[num - 1] = taskbar_win;
            }
        }
        /* Taskbar should never be visually focused */
        taskbar_win->focused = 0;
    }
}
