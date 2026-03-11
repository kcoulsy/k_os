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

    window_on_key_t on_key;
    window_on_mouse_t on_mouse;
    window_on_paint_t on_paint;
    void *user_data;        /* app-specific data */
};

/* Initialize the window manager */
void wm_init(void);

/* Create a new window. Returns NULL on failure. */
window_t *wm_create_window(const char *title, int x, int y, int w, int h);

/* Destroy a window */
void wm_destroy_window(window_t *win);

/* Focus a window (brings to front) */
void wm_focus_window(window_t *win);

/* Process a single event through the window manager */
void wm_handle_event(const event_t *evt);

/* Compose all windows to the framebuffer back buffer */
void wm_compose(void);

/* Get the number of windows */
int wm_get_window_count(void);

#endif
