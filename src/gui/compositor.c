/*
 * compositor.c - Desktop compositor
 *
 * Renders a single frame: polls input devices, dispatches events
 * to the window manager, composites all windows to the framebuffer,
 * and swaps buffers.
 *
 * Called from terminal_readline() during idle time, replacing the
 * old duplicated render loop.
 */

#include "compositor.h"
#include "framebuffer.h"
#include "font.h"
#include "mouse.h"
#include "keyboard.h"
#include "event.h"
#include "window.h"
#include "winsrv.h"
#include "desktop_shell.h"
#include "timer.h"
#include "wallpaper.h"
#include "image.h"

/* Desktop background color */
#define DESKTOP_BG fb_rgb(0x20, 0x40, 0x60)

/* Mouse cursor (12x19 arrow) */
#define CURSOR_W 12
#define CURSOR_H 19

static const u8 cursor_bitmap[CURSOR_H][CURSOR_W] = {
    {1,0,0,0,0,0,0,0,0,0,0,0},
    {1,1,0,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0},
    {1,2,2,2,2,1,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,0,0,0,0,0},
    {1,2,2,2,2,2,2,1,0,0,0,0},
    {1,2,2,2,2,2,2,2,1,0,0,0},
    {1,2,2,2,2,2,2,2,2,1,0,0},
    {1,2,2,2,2,2,2,2,2,2,1,0},
    {1,2,2,2,2,2,2,2,2,2,2,1},
    {1,2,2,2,2,2,2,1,1,1,1,1},
    {1,2,2,2,1,2,2,1,0,0,0,0},
    {1,2,2,1,0,1,2,2,1,0,0,0},
    {1,2,1,0,0,1,2,2,1,0,0,0},
    {1,1,0,0,0,0,1,2,2,1,0,0},
    {1,0,0,0,0,0,1,2,2,1,0,0},
    {0,0,0,0,0,0,0,1,1,0,0,0},
};

/* Previous mouse state for event generation */
static int last_mx = -1, last_my = -1;
static u8 last_btns = 0;

static void poll_input(void) {
    /* Poll keyboard */
    char c;
    while ((c = keyboard_getchar()) != 0) {
        event_t evt;
        evt.type = EVT_KEY_PRESS;
        evt.key.key = c;
        evt.key.modifiers = keyboard_get_modifiers();
        event_push(&evt);
    }

    /* Generate mouse move/button events from driver state */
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
}

static void draw_cursor(void) {
    int mx = mouse_get_x();
    int my = mouse_get_y();
    u32 *fb = fb_get_backbuffer();
    u32 pitch = fb_get_pitch();

    for (int row = 0; row < CURSOR_H; row++) {
        int sy = my + row;
        if (sy < 0 || sy >= FB_HEIGHT) continue;
        u32 *dst = (u32 *)((u8 *)fb + sy * pitch);
        for (int col = 0; col < CURSOR_W; col++) {
            int sx = mx + col;
            if (sx < 0 || sx >= FB_WIDTH) continue;
            u8 pixel = cursor_bitmap[row][col];
            if (pixel == 1)
                dst[sx] = fb_rgb(0x00, 0x00, 0x00);
            else if (pixel == 2)
                dst[sx] = fb_rgb(0xFF, 0xFF, 0xFF);
        }
    }
}

/* Route an input event to the appropriate process's winsrv event queue */
static void route_event_to_process(const event_t *evt) {
    if (evt->type == EVT_KEY_PRESS || evt->type == EVT_KEY_RELEASE) {
        /* Keyboard events go to the focused window's owner */
        u32 pid = winsrv_get_focused_pid();
        if (pid) {
            int num = wm_get_window_count();
            window_t **z = wm_get_z_order();
            win_handle_t handle = WIN_HANDLE_INVALID;
            if (num > 0 && z[num - 1])
                handle = winsrv_handle_from_window(z[num - 1]);

            gui_event_t ge;
            ge.type = (evt->type == EVT_KEY_PRESS) ? GUI_EVT_KEY_PRESS : GUI_EVT_KEY_RELEASE;
            ge.window = handle;
            ge.key.key = evt->key.key;
            ge.key.modifiers = evt->key.modifiers;
            winsrv_push_event(pid, &ge);
        }
    } else if (evt->type == EVT_MOUSE_MOVE || evt->type == EVT_MOUSE_BUTTON) {
        /* Mouse events go to the focused window's owner */
        u32 pid = winsrv_get_focused_pid();
        if (pid) {
            int num = wm_get_window_count();
            window_t **z = wm_get_z_order();
            win_handle_t handle = WIN_HANDLE_INVALID;
            if (num > 0 && z[num - 1])
                handle = winsrv_handle_from_window(z[num - 1]);

            gui_event_t ge;
            ge.type = (evt->type == EVT_MOUSE_MOVE) ? GUI_EVT_MOUSE_MOVE : GUI_EVT_MOUSE_BUTTON;
            ge.window = handle;
            ge.mouse.x = evt->mouse.x;
            ge.mouse.y = evt->mouse.y;
            ge.mouse.buttons = evt->mouse.buttons;
            winsrv_push_event(pid, &ge);
        }
    }
}

void compositor_frame(void) {
    /* Poll input devices */
    poll_input();

    /* Dispatch events to window manager (handles callbacks + decorations) */
    event_t evt;
    while (event_pop(&evt)) {
        wm_handle_event(&evt);
        /* Also route to per-process event queues */
        route_event_to_process(&evt);
    }

    /* Keep taskbar on top */
    desktop_shell_update();

    /* Compose frame: draw wallpaper or solid background */
    const image_t *wp = wallpaper_get();
    if (wp) {
        image_blit(fb_get_backbuffer(), fb_get_pitch(),
                   FB_WIDTH, FB_HEIGHT, 0, 0, wp);
    } else {
        fb_fill_rect(0, 0, FB_WIDTH, FB_HEIGHT, DESKTOP_BG);
    }
    wm_compose();
    draw_cursor();
    fb_swap();
}
