/*
 * winsrv.h - Window server
 *
 * Tracks window ownership by PID and provides per-process event queues.
 * Sits on top of the window manager (window.h) and adds process awareness.
 */

#ifndef WINSRV_H
#define WINSRV_H

#include "types.h"
#include "window.h"

/* Maximum per-process GUI event queue depth */
#define WINSRV_MAX_EVENTS  64

/* GUI event types (delivered to applications) */
#define GUI_EVT_KEY_PRESS     1
#define GUI_EVT_KEY_RELEASE   2
#define GUI_EVT_MOUSE_MOVE    3
#define GUI_EVT_MOUSE_BUTTON  4
#define GUI_EVT_CLOSE         5
#define GUI_EVT_FOCUS         6
#define GUI_EVT_BLUR          7

/* Window handle (index into window table, -1 = invalid) */
typedef s32 win_handle_t;
#define WIN_HANDLE_INVALID  (-1)

/* GUI event delivered to applications */
typedef struct {
    u8 type;
    win_handle_t window;
    union {
        struct { char key; u8 modifiers; } key;
        struct { s32 x, y; u8 buttons; } mouse;   /* content-relative */
        struct { u8 reason; } close;
    };
} gui_event_t;

/* Window info (for listing windows) */
typedef struct {
    win_handle_t handle;
    char title[WM_TITLE_MAX_LEN];
    u32 owner_pid;
    int focused;
    int minimized;
} win_info_t;

/* Initialize the window server */
void winsrv_init(void);

/* Create a window owned by a PID. Returns handle or WIN_HANDLE_INVALID. */
win_handle_t winsrv_create(u32 pid, const char *title, int x, int y, int w, int h);

/* Create a decoration-free window (taskbar, panels). */
win_handle_t winsrv_create_nodecor(u32 pid, const char *title, int x, int y, int w, int h, u32 flags);

/* Destroy a window (validates ownership). Returns 0 on success. */
int winsrv_destroy(win_handle_t handle, u32 pid);

/* Get the backbuffer pointer for a window */
u32 *winsrv_get_buffer(win_handle_t handle, u32 pid);

/* Get the backbuffer pitch (bytes per row) for a window */
u32 winsrv_get_pitch(win_handle_t handle, u32 pid);

/* Mark a window as dirty (needs recomposite) */
void winsrv_commit(win_handle_t handle, u32 pid);

/* Set a window's title */
void winsrv_set_title(win_handle_t handle, u32 pid, const char *title);

/* Request focus for a window */
void winsrv_focus(win_handle_t handle);

/* List all visible windows. Returns count written. */
int winsrv_list(win_info_t *out, int max_count);

/* Push a GUI event to a process's event queue */
void winsrv_push_event(u32 pid, const gui_event_t *evt);

/* Poll an event for a process. Returns 1 if event available, 0 if empty. */
int winsrv_poll_event(u32 pid, gui_event_t *evt);

/* Destroy all windows owned by a PID (called on process exit) */
void winsrv_cleanup_pid(u32 pid);

/* Get the owner PID of the focused window (0 if none) */
u32 winsrv_get_focused_pid(void);

/* Get the owner PID of a window handle */
u32 winsrv_get_owner(win_handle_t handle);

/* Get the underlying window_t for a handle (for compositor use) */
window_t *winsrv_get_window(win_handle_t handle);

/* Get handle from window_t pointer (reverse lookup) */
win_handle_t winsrv_handle_from_window(window_t *win);

#endif
