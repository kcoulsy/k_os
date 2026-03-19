/*
 * window.c - Window manager
 *
 * Z-ordered window list with title bars, dragging, focus, and close buttons.
 * Windows are drawn bottom-to-top (painter's algorithm).
 */

#include "window.h"
#include "framebuffer.h"
#include "font.h"
#include "mouse.h"
#include "memory.h"
#include "vmm.h"
#include "paging.h"
#include "pmm.h"
#include "string.h"

/* Colors */
#define COL_TITLE_ACTIVE    fb_rgb(0x40, 0x80, 0xC0)
#define COL_TITLE_INACTIVE  fb_rgb(0x60, 0x60, 0x60)
#define COL_TITLE_TEXT      fb_rgb(0xFF, 0xFF, 0xFF)
#define COL_BORDER          fb_rgb(0x40, 0x40, 0x40)
#define COL_CLOSE_BG        fb_rgb(0xC0, 0x40, 0x40)
#define COL_CLOSE_X         fb_rgb(0xFF, 0xFF, 0xFF)

/* Window storage */
static window_t windows[WM_MAX_WINDOWS];
static window_t *z_order[WM_MAX_WINDOWS];  /* z_order[0] = bottom */
static int num_windows = 0;

/* Drag state */
static int dragging = 0;
static window_t *drag_window = NULL;
static int drag_offset_x = 0;
static int drag_offset_y = 0;

/* Previous mouse state for button edge detection */
static u8 prev_buttons = 0;

void wm_init(void) {
    num_windows = 0;
    dragging = 0;
    prev_buttons = 0;
    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        windows[i].visible = 0;
        z_order[i] = NULL;
    }
}

window_t *wm_create_window(const char *title, int x, int y, int w, int h) {
    if (num_windows >= WM_MAX_WINDOWS) return NULL;

    /* Find a free window slot */
    window_t *win = NULL;
    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        if (!windows[i].visible) {
            win = &windows[i];
            break;
        }
    }
    if (!win) return NULL;

    win->x = x;
    win->y = y;
    win->width = w;
    win->height = h;
    strncpy(win->title, title, WM_TITLE_MAX_LEN - 1);
    win->title[WM_TITLE_MAX_LEN - 1] = '\0';

    /* Content area (inside decorations) */
    win->content_w = w - 2 * WM_BORDER_WIDTH;
    win->content_h = h - WM_TITLE_HEIGHT - WM_BORDER_WIDTH;
    win->buf_pitch = win->content_w * 4;

    /* Allocate backbuffer for content area */
    u32 buf_size = win->content_w * win->content_h * 4;
    u32 pages = (buf_size + PAGE_SIZE - 1) / PAGE_SIZE;
    win->backbuffer = (u32 *)vmm_alloc_and_map(pages, PAGE_PRESENT | PAGE_RW);
    if (!win->backbuffer) return NULL;
    memset(win->backbuffer, 0, buf_size);

    win->focused = 0;
    win->visible = 1;
    win->maximized = 0;
    win->minimized = 0;
    win->saved_x = win->saved_y = win->saved_w = win->saved_h = 0;
    win->owner_pid = 0;
    win->flags = 0;
    win->on_key = NULL;
    win->on_mouse = NULL;
    win->on_paint = NULL;
    win->user_data = NULL;

    /* Add to z-order (on top) */
    z_order[num_windows] = win;
    num_windows++;

    /* Focus the new window */
    wm_focus_window(win);

    return win;
}

window_t *wm_create_window_nodecor(const char *title, int x, int y, int w, int h, u32 flags) {
    if (num_windows >= WM_MAX_WINDOWS) return NULL;

    window_t *win = NULL;
    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        if (!windows[i].visible) {
            win = &windows[i];
            break;
        }
    }
    if (!win) return NULL;

    win->x = x;
    win->y = y;
    win->width = w;
    win->height = h;
    strncpy(win->title, title, WM_TITLE_MAX_LEN - 1);
    win->title[WM_TITLE_MAX_LEN - 1] = '\0';

    /* No decorations: content fills the entire window */
    win->content_w = w;
    win->content_h = h;
    win->buf_pitch = w * 4;

    u32 buf_size = w * h * 4;
    u32 pages = (buf_size + PAGE_SIZE - 1) / PAGE_SIZE;
    win->backbuffer = (u32 *)vmm_alloc_and_map(pages, PAGE_PRESENT | PAGE_RW);
    if (!win->backbuffer) return NULL;
    memset(win->backbuffer, 0, buf_size);

    win->focused = 0;
    win->visible = 1;
    win->maximized = 0;
    win->minimized = 0;
    win->saved_x = win->saved_y = win->saved_w = win->saved_h = 0;
    win->owner_pid = 0;
    win->flags = flags | WIN_FLAG_NODECOR;
    win->on_key = NULL;
    win->on_mouse = NULL;
    win->on_paint = NULL;
    win->user_data = NULL;

    /* Taskbar windows go at the end of z-order (always on top) */
    z_order[num_windows] = win;
    num_windows++;

    return win;
}

void wm_destroy_window(window_t *win) {
    if (!win || !win->visible) return;

    /* Free backbuffer */
    if (win->backbuffer) {
        u32 buf_size = win->content_w * win->content_h * 4;
        u32 pages = (buf_size + PAGE_SIZE - 1) / PAGE_SIZE;
        vmm_free_and_unmap(win->backbuffer, pages);
        win->backbuffer = NULL;
    }

    win->visible = 0;

    /* Remove from z-order */
    int idx = -1;
    for (int i = 0; i < num_windows; i++) {
        if (z_order[i] == win) { idx = i; break; }
    }
    if (idx >= 0) {
        for (int i = idx; i < num_windows - 1; i++)
            z_order[i] = z_order[i + 1];
        z_order[num_windows - 1] = NULL;
        num_windows--;
    }

    /* Focus topmost remaining window */
    if (num_windows > 0)
        wm_focus_window(z_order[num_windows - 1]);

    if (drag_window == win) {
        dragging = 0;
        drag_window = NULL;
    }
}

void wm_focus_window(window_t *win) {
    if (!win || !win->visible) return;

    /* Unfocus all */
    for (int i = 0; i < num_windows; i++)
        if (z_order[i]) z_order[i]->focused = 0;

    /* Move to top of z-order */
    int idx = -1;
    for (int i = 0; i < num_windows; i++) {
        if (z_order[i] == win) { idx = i; break; }
    }
    if (idx >= 0 && idx < num_windows - 1) {
        for (int i = idx; i < num_windows - 1; i++)
            z_order[i] = z_order[i + 1];
        z_order[num_windows - 1] = win;
    }

    win->focused = 1;
}

/* Reallocate backbuffer after a resize */
static int realloc_backbuffer(window_t *win) {
    /* Free old backbuffer */
    if (win->backbuffer) {
        u32 old_size = win->content_w * win->content_h * 4;
        u32 old_pages = (old_size + PAGE_SIZE - 1) / PAGE_SIZE;
        vmm_free_and_unmap(win->backbuffer, old_pages);
        win->backbuffer = NULL;
    }

    /* Recalculate content area */
    win->content_w = win->width - 2 * WM_BORDER_WIDTH;
    win->content_h = win->height - WM_TITLE_HEIGHT - WM_BORDER_WIDTH;
    win->buf_pitch = win->content_w * 4;

    /* Allocate new backbuffer */
    u32 buf_size = win->content_w * win->content_h * 4;
    u32 pages = (buf_size + PAGE_SIZE - 1) / PAGE_SIZE;
    win->backbuffer = (u32 *)vmm_alloc_and_map(pages, PAGE_PRESENT | PAGE_RW);
    if (!win->backbuffer) return -1;
    memset(win->backbuffer, 0, buf_size);
    return 0;
}

void wm_toggle_maximize(window_t *win) {
    if (!win || !win->visible) return;

    if (!win->maximized) {
        /* Save current geometry */
        win->saved_x = win->x;
        win->saved_y = win->y;
        win->saved_w = win->width;
        win->saved_h = win->height;

        /* Maximize to full screen */
        win->x = 0;
        win->y = 0;
        win->width = FB_WIDTH;
        win->height = FB_HEIGHT;
        win->maximized = 1;
    } else {
        /* Restore saved geometry */
        win->x = win->saved_x;
        win->y = win->saved_y;
        win->width = win->saved_w;
        win->height = win->saved_h;
        win->maximized = 0;
    }

    realloc_backbuffer(win);
}

void wm_minimize_window(window_t *win) {
    if (!win || !win->visible || win->minimized) return;
    win->minimized = 1;
    win->focused = 0;

    /* Focus the next visible non-minimized window below */
    for (int i = num_windows - 1; i >= 0; i--) {
        window_t *w = z_order[i];
        if (w && w->visible && !w->minimized && !(w->flags & WIN_FLAG_TASKBAR)) {
            w->focused = 1;
            break;
        }
    }
}

void wm_unminimize_window(window_t *win) {
    if (!win || !win->visible || !win->minimized) return;
    win->minimized = 0;
    wm_focus_window(win);
}

/* Hit test: check if (mx,my) is in the close button area */
static int hit_close_button(window_t *win, int mx, int my) {
    int bx = win->x + win->width - WM_BORDER_WIDTH - WM_TITLE_HEIGHT;
    int by = win->y;
    return mx >= bx && mx < bx + WM_TITLE_HEIGHT &&
           my >= by && my < by + WM_TITLE_HEIGHT;
}

/* Hit test: check if (mx,my) is in the maximize button area */
static int hit_maximize_button(window_t *win, int mx, int my) {
    int bx = win->x + win->width - WM_BORDER_WIDTH - 2 * WM_TITLE_HEIGHT;
    int by = win->y;
    return mx >= bx && mx < bx + WM_TITLE_HEIGHT &&
           my >= by && my < by + WM_TITLE_HEIGHT;
}

/* Hit test: check if (mx,my) is in the minimize button area */
static int hit_minimize_button(window_t *win, int mx, int my) {
    int bx = win->x + win->width - WM_BORDER_WIDTH - 3 * WM_TITLE_HEIGHT;
    int by = win->y;
    return mx >= bx && mx < bx + WM_TITLE_HEIGHT &&
           my >= by && my < by + WM_TITLE_HEIGHT;
}

/* Hit test: check if (mx,my) is in the title bar */
static int hit_title_bar(window_t *win, int mx, int my) {
    return mx >= win->x && mx < win->x + win->width &&
           my >= win->y && my < win->y + WM_TITLE_HEIGHT;
}

/* Hit test: check if (mx,my) is in the window content area */
static int hit_content(window_t *win, int mx, int my) {
    int cx = win->x + WM_BORDER_WIDTH;
    int cy = win->y + WM_TITLE_HEIGHT;
    return mx >= cx && mx < cx + win->content_w &&
           my >= cy && my < cy + win->content_h;
}

/* Hit test: check if (mx,my) is anywhere in the window */
static int hit_window(window_t *win, int mx, int my) {
    return mx >= win->x && mx < win->x + win->width &&
           my >= win->y && my < win->y + win->height;
}

void wm_handle_event(const event_t *evt) {
    if (evt->type == EVT_KEY_PRESS || evt->type == EVT_KEY_RELEASE) {
        /* Keyboard events go to the topmost non-taskbar focused window */
        for (int i = num_windows - 1; i >= 0; i--) {
            window_t *win = z_order[i];
            if (!win || !win->visible || win->minimized) continue;
            if (win->flags & WIN_FLAG_TASKBAR) continue;
            if (win->on_key && evt->type == EVT_KEY_PRESS) {
                win->on_key(win, evt->key.key, evt->key.modifiers);
            }
            break;
        }
        return;
    }

    if (evt->type == EVT_MOUSE_MOVE || evt->type == EVT_MOUSE_BUTTON) {
        int mx = mouse_get_x();
        int my = mouse_get_y();
        u8 buttons = mouse_get_buttons();
        u8 just_pressed = buttons & ~prev_buttons;
        (void)(~buttons & prev_buttons);  /* just_released - unused for now */

        /* Handle dragging */
        if (dragging && drag_window) {
            if (buttons & MOUSE_LEFT) {
                drag_window->x = mx - drag_offset_x;
                drag_window->y = my - drag_offset_y;
            } else {
                dragging = 0;
                drag_window = NULL;
            }
            prev_buttons = buttons;
            return;
        }

        /* Check for clicks on windows (top to bottom z-order) */
        if (just_pressed & MOUSE_LEFT) {
            for (int i = num_windows - 1; i >= 0; i--) {
                window_t *win = z_order[i];
                if (!win || !win->visible || win->minimized) continue;

                if (hit_window(win, mx, my)) {
                    /* NODECOR windows: deliver clicks directly, no dragging */
                    if (win->flags & WIN_FLAG_NODECOR) {
                        if (win->on_mouse) {
                            int cx = mx - win->x;
                            int cy = my - win->y;
                            win->on_mouse(win, cx, cy, buttons);
                        }
                    } else {
                        /* Focus this window */
                        if (!win->focused)
                            wm_focus_window(win);

                        if (hit_close_button(win, mx, my)) {
                            wm_destroy_window(win);
                        } else if (hit_minimize_button(win, mx, my)) {
                            wm_minimize_window(win);
                        } else if (hit_maximize_button(win, mx, my)) {
                            wm_toggle_maximize(win);
                        } else if (hit_title_bar(win, mx, my)) {
                            /* Start dragging (not when maximized) */
                            if (!win->maximized) {
                                dragging = 1;
                                drag_window = win;
                                drag_offset_x = mx - win->x;
                                drag_offset_y = my - win->y;
                            }
                        } else if (hit_content(win, mx, my)) {
                            if (win->on_mouse) {
                                int cx = mx - win->x - WM_BORDER_WIDTH;
                                int cy = my - win->y - WM_TITLE_HEIGHT;
                                win->on_mouse(win, cx, cy, buttons);
                            }
                        }
                    }
                    break;  /* Only top window gets the click */
                }
            }
        }

        /* Deliver mouse moves to focused window's content area */
        if (evt->type == EVT_MOUSE_MOVE && num_windows > 0) {
            window_t *focused = z_order[num_windows - 1];
            if (focused && focused->on_mouse && !focused->minimized) {
                if (focused->flags & WIN_FLAG_NODECOR) {
                    if (hit_window(focused, mx, my)) {
                        int cx = mx - focused->x;
                        int cy = my - focused->y;
                        focused->on_mouse(focused, cx, cy, buttons);
                    }
                } else if (hit_content(focused, mx, my)) {
                    int cx = mx - focused->x - WM_BORDER_WIDTH;
                    int cy = my - focused->y - WM_TITLE_HEIGHT;
                    focused->on_mouse(focused, cx, cy, buttons);
                }
            }
        }

        prev_buttons = buttons;
    }
}

/* Draw a single window to the framebuffer back buffer */
static void draw_window(window_t *win) {
    if (!win || !win->visible || win->minimized) return;

    u32 *fb = fb_get_backbuffer();
    u32 pitch = fb_get_pitch();

    /* Decoration-free windows (taskbar, desktop background) */
    if (win->flags & WIN_FLAG_NODECOR) {
        if (win->on_paint) win->on_paint(win);
        fb_blit(win->x, win->y, win->content_w, win->content_h, win->backbuffer);
        return;
    }

    u32 title_col = win->focused ? COL_TITLE_ACTIVE : COL_TITLE_INACTIVE;

    /* Draw border */
    fb_fill_rect(win->x, win->y, win->width, win->height, COL_BORDER);

    /* Draw title bar */
    fb_fill_rect(win->x + WM_BORDER_WIDTH, win->y,
                 win->width - 2 * WM_BORDER_WIDTH, WM_TITLE_HEIGHT, title_col);

    /* Draw title text */
    font_draw_string(fb, pitch, win->x + WM_BORDER_WIDTH + 4,
                     win->y + 2, win->title, COL_TITLE_TEXT, title_col);

    /* Draw close button (X icon) */
    int cbx = win->x + win->width - WM_BORDER_WIDTH - WM_TITLE_HEIGHT;
    fb_fill_rect(cbx, win->y, WM_TITLE_HEIGHT, WM_TITLE_HEIGHT, COL_CLOSE_BG);
    {
        u32 ic = COL_CLOSE_X;
        int ox = cbx + 5, oy = win->y + 5;
        /* Draw a 10x10 X shape, 2px thick lines */
        for (int i = 0; i < 10; i++) {
            fb_put_pixel(ox + i, oy + i, ic);
            fb_put_pixel(ox + i + 1, oy + i, ic);
            fb_put_pixel(ox + 9 - i, oy + i, ic);
            fb_put_pixel(ox + 9 - i - 1, oy + i, ic);
        }
    }

    /* Draw maximize/restore button */
    int mbx = win->x + win->width - WM_BORDER_WIDTH - 2 * WM_TITLE_HEIGHT;
    fb_fill_rect(mbx, win->y, WM_TITLE_HEIGHT, WM_TITLE_HEIGHT, title_col);
    {
        u32 ic = COL_TITLE_TEXT;
        int ox = mbx + 5, oy = win->y + 4;
        if (win->maximized) {
            /* Restore icon: two overlapping rectangles (8x8 each, offset by 2px) */
            /* Back rectangle (upper-right) */
            for (int i = 0; i < 7; i++) {
                fb_put_pixel(ox + 3 + i, oy, ic);      /* top */
                fb_put_pixel(ox + 3 + i, oy + 1, ic);  /* thick top */
            }
            for (int j = 0; j <= 6; j++) {
                fb_put_pixel(ox + 9, oy + j, ic);      /* right side */
            }
            fb_put_pixel(ox + 3, oy + 2, ic);          /* left side stub */
            /* Bottom stub visible below front rect */
            for (int i = 7; i <= 9; i++)
                fb_put_pixel(ox + i, oy + 6, ic);
            /* Front rectangle (lower-left) */
            for (int i = 0; i < 8; i++) {
                fb_put_pixel(ox + i, oy + 3, ic);       /* top */
                fb_put_pixel(ox + i, oy + 4, ic);       /* thick top */
                fb_put_pixel(ox + i, oy + 10, ic);      /* bottom */
            }
            for (int j = 3; j <= 10; j++) {
                fb_put_pixel(ox, oy + j, ic);           /* left */
                fb_put_pixel(ox + 7, oy + j, ic);       /* right */
            }
        } else {
            /* Maximize icon: single rectangle outline */
            for (int i = 0; i < 10; i++) {
                fb_put_pixel(ox + i, oy, ic);
                fb_put_pixel(ox + i, oy + 1, ic);  /* thick top bar */
                fb_put_pixel(ox + i, oy + 9, ic);
            }
            for (int j = 0; j <= 9; j++) {
                fb_put_pixel(ox, oy + j, ic);
                fb_put_pixel(ox + 9, oy + j, ic);
            }
        }
    }

    /* Draw minimize button (horizontal line) */
    int mnx = win->x + win->width - WM_BORDER_WIDTH - 3 * WM_TITLE_HEIGHT;
    fb_fill_rect(mnx, win->y, WM_TITLE_HEIGHT, WM_TITLE_HEIGHT, title_col);
    {
        u32 ic = COL_TITLE_TEXT;
        int ox = mnx + 5, oy = win->y + 13;
        /* Horizontal bar, 10px wide, 2px tall */
        for (int i = 0; i < 10; i++) {
            fb_put_pixel(ox + i, oy, ic);
            fb_put_pixel(ox + i, oy + 1, ic);
        }
    }

    /* Blit window content backbuffer */
    if (win->on_paint) win->on_paint(win);

    int cx = win->x + WM_BORDER_WIDTH;
    int cy = win->y + WM_TITLE_HEIGHT;
    fb_blit(cx, cy, win->content_w, win->content_h, win->backbuffer);
}

void wm_compose(void) {
    /* Draw all windows bottom to top */
    for (int i = 0; i < num_windows; i++) {
        draw_window(z_order[i]);
    }
}

int wm_get_window_count(void) {
    return num_windows;
}

window_t *wm_get_window_by_index(int index) {
    if (index < 0 || index >= WM_MAX_WINDOWS) return NULL;
    return &windows[index];
}

window_t **wm_get_z_order(void) {
    return z_order;
}
