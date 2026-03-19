/*
 * desktop_shell.c - Desktop shell (taskbar + start menu)
 *
 * Creates a taskbar at the bottom of the screen that shows
 * all open windows. Includes a start menu button that opens
 * a popup menu listing available applications.
 */

#include "desktop_shell.h"
#include "winsrv.h"
#include "window.h"
#include "framebuffer.h"
#include "font.h"
#include "mouse.h"
#include "string.h"
#include "terminal.h"
#include "calculator.h"
#include "start_icon.h"

/* Taskbar dimensions */
#define TASKBAR_HEIGHT  28

/* Colors */
#define COL_TASKBAR_BG      fb_rgb(0x1A, 0x1A, 0x2E)
#define COL_TASKBAR_BTN     fb_rgb(0x30, 0x30, 0x50)
#define COL_TASKBAR_BTN_ACT fb_rgb(0x40, 0x60, 0x90)
#define COL_TASKBAR_TEXT    fb_rgb(0xE0, 0xE0, 0xE0)
#define COL_TASKBAR_BORDER  fb_rgb(0x50, 0x50, 0x70)

/* Start menu colors */
#define COL_MENU_BG         fb_rgb(0x20, 0x20, 0x38)
#define COL_MENU_HOVER      fb_rgb(0x38, 0x50, 0x78)
#define COL_MENU_BORDER     fb_rgb(0x50, 0x50, 0x70)
#define COL_MENU_TEXT       fb_rgb(0xE0, 0xE0, 0xE0)
#define COL_MENU_SEPARATOR  fb_rgb(0x40, 0x40, 0x58)

/* Taskbar state */
static win_handle_t taskbar_handle = WIN_HANDLE_INVALID;
static window_t *taskbar_win = NULL;

/* Cached window list for click handling */
#define MAX_TASKBAR_ITEMS 12
static win_info_t taskbar_items[MAX_TASKBAR_ITEMS];
static int taskbar_item_count = 0;

/* Button geometry */
#define START_BTN_X     2
#define START_BTN_W     28
#define BTN_WIDTH       140
#define BTN_HEIGHT      22
#define BTN_MARGIN      4
#define BTN_START_X     (START_BTN_X + START_BTN_W + BTN_MARGIN)
#define BTN_Y           3

/* --- App registry --- */

typedef struct {
    const char *name;
    void (*launch)(void);
} app_entry_t;

static const app_entry_t app_list[] = {
    { "Terminal",    terminal_open   },
    { "Calculator",  calculator_open },
};
#define APP_COUNT (sizeof(app_list) / sizeof(app_list[0]))

/* --- Start menu state --- */

#define MENU_WIDTH      160
#define MENU_ITEM_H     28
#define MENU_PADDING    4
#define MENU_HEIGHT     ((int)(APP_COUNT * MENU_ITEM_H + 2 * MENU_PADDING + 2))

static int start_menu_open = 0;
static win_handle_t menu_handle = WIN_HANDLE_INVALID;
static window_t *menu_win = NULL;
static int menu_hover_index = -1;  /* which item is hovered */

/*
 * Note: The window manager (window.c) already does button edge detection.
 * NODECOR on_mouse callbacks are only invoked on fresh left-click (just_pressed).
 * So we don't need our own prev_buttons tracking here.
 */

/* Draw a filled button */
static void draw_button(u32 *buf, u32 pitch, int x, int y, int w, int h,
                        u32 bg, u32 border) {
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

/* Blit the start icon with color-key transparency (0 = transparent) */
static void draw_start_icon(u32 *buf, u32 pitch, int dx, int dy,
                            int clip_w, int clip_h) {
    for (int iy = 0; iy < START_ICON_H; iy++) {
        if (dy + iy < 0 || dy + iy >= clip_h) continue;
        u32 *row = (u32 *)((u8 *)buf + (dy + iy) * pitch);
        for (int ix = 0; ix < START_ICON_W; ix++) {
            if (dx + ix < 0 || dx + ix >= clip_w) continue;
            u32 px = start_icon_data[iy * START_ICON_W + ix];
            if (px != 0)
                row[dx + ix] = px;
        }
    }
}

/* --- Start menu popup --- */

static void start_menu_show(void);
static void start_menu_hide(void);

static void menu_on_paint(window_t *win) {
    u32 *buf = win->backbuffer;
    u32 pitch = win->buf_pitch;
    int w = win->content_w;
    int h = win->content_h;

    /* Compute hover from global mouse position (since WM doesn't deliver
     * mouse-move events to non-focused NODECOR windows) */
    {
        int mx = mouse_get_x() - win->x;
        int my = mouse_get_y() - win->y;
        int item_y_start = MENU_PADDING + 1;
        if (mx >= 0 && mx < w &&
            my >= item_y_start && my < item_y_start + (int)APP_COUNT * MENU_ITEM_H) {
            menu_hover_index = (my - item_y_start) / MENU_ITEM_H;
            if (menu_hover_index >= (int)APP_COUNT)
                menu_hover_index = -1;
        } else {
            menu_hover_index = -1;
        }
    }

    /* Fill background */
    for (int y = 0; y < h; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        for (int x = 0; x < w; x++)
            row[x] = COL_MENU_BG;
    }

    /* Border */
    for (int y = 0; y < h; y++) {
        u32 *row = (u32 *)((u8 *)buf + y * pitch);
        if (y == 0 || y == h - 1) {
            for (int x = 0; x < w; x++)
                row[x] = COL_MENU_BORDER;
        } else {
            row[0] = COL_MENU_BORDER;
            row[w - 1] = COL_MENU_BORDER;
        }
    }

    /* Draw app entries */
    for (int i = 0; i < (int)APP_COUNT; i++) {
        int iy = MENU_PADDING + 1 + i * MENU_ITEM_H;
        u32 bg = (i == menu_hover_index) ? COL_MENU_HOVER : COL_MENU_BG;

        /* Hover highlight */
        if (i == menu_hover_index) {
            for (int dy = 0; dy < MENU_ITEM_H; dy++) {
                if (iy + dy <= 0 || iy + dy >= h - 1) continue;
                u32 *row = (u32 *)((u8 *)buf + (iy + dy) * pitch);
                for (int dx = 1; dx < w - 1; dx++)
                    row[dx] = bg;
            }
        }

        /* App name text */
        int text_y = iy + (MENU_ITEM_H - FONT_HEIGHT) / 2;
        font_draw_string(buf, pitch, 12, text_y,
                        app_list[i].name, COL_MENU_TEXT, bg);

        /* Separator line between items (except after last) */
        if (i < (int)APP_COUNT - 1) {
            int sep_y = iy + MENU_ITEM_H;
            if (sep_y > 0 && sep_y < h - 1) {
                u32 *row = (u32 *)((u8 *)buf + sep_y * pitch);
                for (int x = 8; x < w - 8; x++)
                    row[x] = COL_MENU_SEPARATOR;
            }
        }
    }
}

static void menu_on_mouse(window_t *win, int x, int y, u8 buttons) {
    (void)win;
    (void)x;

    /* Update hover index based on mouse position */
    int item_y_start = MENU_PADDING + 1;
    if (y >= item_y_start && y < item_y_start + (int)APP_COUNT * MENU_ITEM_H) {
        menu_hover_index = (y - item_y_start) / MENU_ITEM_H;
        if (menu_hover_index >= (int)APP_COUNT)
            menu_hover_index = -1;
    } else {
        menu_hover_index = -1;
    }

    /* WM only calls us on fresh left-click, so just act on it */
    if (buttons & 0x01) {
        if (menu_hover_index >= 0 && menu_hover_index < (int)APP_COUNT) {
            void (*launch)(void) = app_list[menu_hover_index].launch;
            start_menu_hide();
            launch();
        }
    }
}

static void start_menu_show(void) {
    if (start_menu_open) return;

    if (menu_handle == WIN_HANDLE_INVALID) {
        /* Create the menu window for the first time */
        int menu_x = START_BTN_X;
        int menu_y = FB_HEIGHT - TASKBAR_HEIGHT - MENU_HEIGHT;
        menu_handle = winsrv_create_nodecor(0, "StartMenu",
                                             menu_x, menu_y,
                                             MENU_WIDTH, MENU_HEIGHT,
                                             WIN_FLAG_TASKBAR);
        if (menu_handle != WIN_HANDLE_INVALID) {
            menu_win = winsrv_get_window(menu_handle);
            if (menu_win) {
                menu_win->on_paint = menu_on_paint;
                menu_win->on_mouse = menu_on_mouse;
            }
        }
    } else {
        /* Show existing menu window */
        if (menu_win) {
            menu_win->visible = 1;
        }
    }

    menu_hover_index = -1;
    start_menu_open = 1;
}

static void start_menu_hide(void) {
    if (!start_menu_open) return;
    if (menu_win) {
        menu_win->visible = 0;
    }
    start_menu_open = 0;
    menu_hover_index = -1;
}

/* --- Taskbar painting --- */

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

    /* Draw start button */
    {
        u32 bg = start_menu_open ? COL_TASKBAR_BTN_ACT : COL_TASKBAR_BTN;
        draw_button(buf, pitch, START_BTN_X, BTN_Y, START_BTN_W, BTN_HEIGHT,
                    bg, COL_TASKBAR_BORDER);

        /* Center the 16x16 icon inside the button */
        int icon_x = START_BTN_X + (START_BTN_W - START_ICON_W) / 2;
        int icon_y = BTN_Y + (BTN_HEIGHT - START_ICON_H) / 2;
        draw_start_icon(buf, pitch, icon_x, icon_y, w, h);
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

/* --- Taskbar mouse handling --- */

static void taskbar_on_mouse(window_t *win, int x, int y, u8 buttons) {
    (void)win;

    /* WM only calls NODECOR on_mouse on fresh left-click */
    if (!(buttons & 0x01)) return;

    /* Check button row bounds */
    if (y < BTN_Y || y >= BTN_Y + BTN_HEIGHT) {
        /* Click outside button area - close menu if open */
        if (start_menu_open) start_menu_hide();
        return;
    }

    /* Check start button */
    if (x >= START_BTN_X && x < START_BTN_X + START_BTN_W) {
        if (start_menu_open)
            start_menu_hide();
        else
            start_menu_show();
        return;
    }

    /* Close start menu on any other taskbar click */
    if (start_menu_open) start_menu_hide();

    /* Check window buttons */
    int bx = BTN_START_X;
    for (int i = 0; i < taskbar_item_count; i++) {
        if (x >= bx && x < bx + BTN_WIDTH) {
            window_t *target = winsrv_get_window(taskbar_items[i].handle);
            if (target && target->minimized) {
                wm_unminimize_window(target);
            } else if (taskbar_items[i].focused) {
                if (target) wm_minimize_window(target);
            } else {
                winsrv_focus(taskbar_items[i].handle);
            }
            return;
        }
        bx += BTN_WIDTH + BTN_MARGIN;
    }
}

/* --- Public API --- */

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

    /* Keep menu on top if open (just below taskbar) */
    if (start_menu_open && menu_win && menu_win->visible) {
        int num = wm_get_window_count();
        window_t **z = wm_get_z_order();
        /* Menu should be second-to-last (taskbar is last) */
        int menu_idx = -1;
        int taskbar_idx = -1;
        for (int i = 0; i < num; i++) {
            if (z[i] == menu_win) menu_idx = i;
            if (z[i] == taskbar_win) taskbar_idx = i;
        }
        /* Move menu to just before taskbar */
        if (menu_idx >= 0 && taskbar_idx >= 0 && menu_idx < taskbar_idx - 1) {
            /* Remove menu from current position */
            for (int i = menu_idx; i < num - 1; i++)
                z[i] = z[i + 1];
            /* Taskbar should now be at num-1, put menu at num-2 */
            z[num - 1] = taskbar_win;
            z[num - 2] = menu_win;
        }
        menu_win->focused = 0;
    }

    /* Close menu if user clicked on a regular window (check if any non-shell window got focused) */
    if (start_menu_open && menu_win) {
        /* If the menu is no longer receiving events (something else got focus),
         * and the taskbar isn't being interacted with, close the menu.
         * Simple heuristic: close if any regular window gets focused. */
        int num = wm_get_window_count();
        window_t **z = wm_get_z_order();
        for (int i = 0; i < num; i++) {
            if (z[i] != taskbar_win && z[i] != menu_win &&
                z[i]->focused && z[i]->visible) {
                start_menu_hide();
                break;
            }
        }
    }
}
