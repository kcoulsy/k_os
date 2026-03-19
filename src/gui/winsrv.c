/*
 * winsrv.c - Window server
 *
 * Adds process ownership and per-process event queues on top of
 * the window manager (window.c). Provides the kernel-side API
 * that GUI syscalls call into.
 */

#include "winsrv.h"
#include "window.h"
#include "string.h"
#include "process.h"

/* Per-process event queue */
typedef struct {
    gui_event_t events[WINSRV_MAX_EVENTS];
    volatile u32 head;
    volatile u32 tail;
} proc_event_queue_t;

/* One event queue per possible process */
static proc_event_queue_t event_queues[MAX_PROCESSES];

void winsrv_init(void) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        event_queues[i].head = 0;
        event_queues[i].tail = 0;
    }
}

/* Find the event queue index for a PID (linear scan of process table) */
static int pid_to_index(u32 pid) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (process_table[i].pid == pid)
            return i;
    }
    return -1;
}

win_handle_t winsrv_create(u32 pid, const char *title, int x, int y, int w, int h) {
    window_t *win = wm_create_window(title, x, y, w, h);
    if (!win) return WIN_HANDLE_INVALID;

    win->owner_pid = pid;

    /* Return the index in the window array as the handle */
    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        if (wm_get_window_by_index(i) == win)
            return (win_handle_t)i;
    }

    return WIN_HANDLE_INVALID;
}

win_handle_t winsrv_create_nodecor(u32 pid, const char *title, int x, int y, int w, int h, u32 flags) {
    window_t *win = wm_create_window_nodecor(title, x, y, w, h, flags);
    if (!win) return WIN_HANDLE_INVALID;

    win->owner_pid = pid;

    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        if (wm_get_window_by_index(i) == win)
            return (win_handle_t)i;
    }

    return WIN_HANDLE_INVALID;
}

int winsrv_destroy(win_handle_t handle, u32 pid) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return -1;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return -1;

    /* Validate ownership (pid 0 = kernel, always allowed) */
    if (pid != 0 && win->owner_pid != pid) return -1;

    wm_destroy_window(win);
    return 0;
}

u32 *winsrv_get_buffer(win_handle_t handle, u32 pid) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return NULL;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return NULL;
    if (pid != 0 && win->owner_pid != pid) return NULL;

    return win->backbuffer;
}

u32 winsrv_get_pitch(win_handle_t handle, u32 pid) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return 0;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return 0;
    if (pid != 0 && win->owner_pid != pid) return 0;

    return win->buf_pitch;
}

void winsrv_commit(win_handle_t handle, u32 pid) {
    /* Currently a no-op since the compositor repaints every frame.
     * In the future this could set a dirty flag for optimization. */
    (void)handle;
    (void)pid;
}

void winsrv_set_title(win_handle_t handle, u32 pid, const char *title) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return;
    if (pid != 0 && win->owner_pid != pid) return;

    strncpy(win->title, title, WM_TITLE_MAX_LEN - 1);
    win->title[WM_TITLE_MAX_LEN - 1] = '\0';
}

void winsrv_focus(win_handle_t handle) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return;

    wm_focus_window(win);
}

int winsrv_list(win_info_t *out, int max_count) {
    int count = 0;
    int num = wm_get_window_count();
    window_t **z = wm_get_z_order();

    for (int i = 0; i < num && count < max_count; i++) {
        window_t *win = z[i];
        if (!win || !win->visible) continue;
        /* Skip taskbar/nodecor windows from the listing */
        if (win->flags & WIN_FLAG_TASKBAR) continue;

        out[count].handle = winsrv_handle_from_window(win);
        strncpy(out[count].title, win->title, WM_TITLE_MAX_LEN - 1);
        out[count].title[WM_TITLE_MAX_LEN - 1] = '\0';
        out[count].owner_pid = win->owner_pid;
        out[count].focused = win->focused;
        out[count].minimized = win->minimized;
        count++;
    }

    return count;
}

void winsrv_push_event(u32 pid, const gui_event_t *evt) {
    int idx = pid_to_index(pid);
    if (idx < 0) return;

    proc_event_queue_t *q = &event_queues[idx];
    u32 next = (q->head + 1) % WINSRV_MAX_EVENTS;
    if (next == q->tail) return;  /* Queue full, drop event */

    q->events[q->head] = *evt;
    q->head = next;
}

int winsrv_poll_event(u32 pid, gui_event_t *evt) {
    int idx = pid_to_index(pid);
    if (idx < 0) return 0;

    proc_event_queue_t *q = &event_queues[idx];
    if (q->head == q->tail) return 0;  /* Empty */

    *evt = q->events[q->tail];
    q->tail = (q->tail + 1) % WINSRV_MAX_EVENTS;
    return 1;
}

void winsrv_cleanup_pid(u32 pid) {
    /* Destroy all windows owned by this PID */
    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        window_t *win = wm_get_window_by_index(i);
        if (win && win->visible && win->owner_pid == pid) {
            wm_destroy_window(win);
        }
    }

    /* Clear event queue */
    int idx = pid_to_index(pid);
    if (idx >= 0) {
        event_queues[idx].head = 0;
        event_queues[idx].tail = 0;
    }
}

u32 winsrv_get_focused_pid(void) {
    int num = wm_get_window_count();
    window_t **z = wm_get_z_order();

    if (num > 0 && z[num - 1] && z[num - 1]->focused)
        return z[num - 1]->owner_pid;

    return 0;
}

u32 winsrv_get_owner(win_handle_t handle) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return 0;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return 0;

    return win->owner_pid;
}

window_t *winsrv_get_window(win_handle_t handle) {
    if (handle < 0 || handle >= WM_MAX_WINDOWS) return NULL;

    window_t *win = wm_get_window_by_index(handle);
    if (!win || !win->visible) return NULL;

    return win;
}

win_handle_t winsrv_handle_from_window(window_t *win) {
    if (!win) return WIN_HANDLE_INVALID;

    for (int i = 0; i < WM_MAX_WINDOWS; i++) {
        if (wm_get_window_by_index(i) == win)
            return (win_handle_t)i;
    }

    return WIN_HANDLE_INVALID;
}
