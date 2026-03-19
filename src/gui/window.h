/*
 * window.h - Window manager
 *
 * Manages a z-ordered list of windows with title bars, focus, and dragging.
 */

#ifndef WINDOW_H
#define WINDOW_H

#include "types.h"
#include "event.h"

#define WM_MAX_WINDOWS   16
#define WM_TITLE_HEIGHT  20
#define WM_BORDER_WIDTH  1
#define WM_TITLE_MAX_LEN 64

/* Window flags */
#define WIN_FLAG_TASKBAR    0x01  /* Always on top, no decorations, excluded from taskbar list */
#define WIN_FLAG_NODECOR    0x02  /* No title bar or border */

/* Forward declaration */
typedef struct window window_t;

/* Window callback types */
typedef void (*window_on_key_t)(window_t *win, char key, u8 modifiers);
typedef void (*window_on_mouse_t)(window_t *win, int x, int y, u8 buttons);
typedef void (*window_on_paint_t)(window_t *win);

struct window {
    int x, y;               /* position on screen */
    int width, height;      /* total size including decorations */
    char title[WM_TITLE_MAX_LEN];
    u32 *backbuffer;        /* window content pixel buffer */
    u32 buf_pitch;          /* bytes per scanline of backbuffer */
    int content_w;          /* content area width */
    int content_h;          /* content area height */
    int focused;
    int visible;
    int maximized;
    int minimized;
    int saved_x, saved_y, saved_w, saved_h;
    u32 owner_pid;          /* PID of owning process (0 = kernel/unowned) */
    u32 flags;              /* WIN_FLAG_* */

    window_on_key_t on_key;
    window_on_mouse_t on_mouse;
    window_on_paint_t on_paint;
    void *user_data;        /* app-specific data */
};

/* Initialize the window manager */
void wm_init(void);

/* Create a new window. Returns NULL on failure. */
window_t *wm_create_window(const char *title, int x, int y, int w, int h);

/* Create a decoration-free window (taskbar, panels). Content fills entire area. */
window_t *wm_create_window_nodecor(const char *title, int x, int y, int w, int h, u32 flags);

/* Destroy a window */
void wm_destroy_window(window_t *win);

/* Focus a window (brings to front) */
void wm_focus_window(window_t *win);

/* Process a single event through the window manager */
void wm_handle_event(const event_t *evt);

/* Compose all windows to the framebuffer back buffer */
void wm_compose(void);

/* Toggle maximize/restore on a window */
void wm_toggle_maximize(window_t *win);

/* Minimize a window (hide from view, still in z-order) */
void wm_minimize_window(window_t *win);

/* Restore a minimized window */
void wm_unminimize_window(window_t *win);

/* Get the number of windows */
int wm_get_window_count(void);

/* Get the internal window array (for winsrv handle-based access) */
window_t *wm_get_window_by_index(int index);

/* Get the z-order array for iteration */
window_t **wm_get_z_order(void);

#endif
