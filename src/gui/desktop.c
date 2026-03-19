/*
 * desktop.c - Desktop compositor and main GUI loop
 *
 * Main loop: poll events -> dispatch to window manager -> compose -> swap.
 * Renders at ~30fps (every 3rd timer tick at 100Hz).
 */

#include "desktop.h"
#include "framebuffer.h"
#include "font.h"
#include "mouse.h"
#include "keyboard.h"
#include "event.h"
#include "window.h"
#include "timer.h"
#include "string.h"
#include "wallpaper.h"

/* Desktop background color */
#define DESKTOP_BG fb_rgb(0x20, 0x40, 0x60)

/* Mouse cursor (simple 12x19 arrow) */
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

/* Poll keyboard and mouse into event queue */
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

    /* Mouse events are pushed from the IRQ handler tracking state.
     * We generate a MOUSE_MOVE event each frame if position changed. */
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
                dst[sx] = fb_rgb(0x00, 0x00, 0x00);   /* border */
            else if (pixel == 2)
                dst[sx] = fb_rgb(0xFF, 0xFF, 0xFF);   /* fill */
        }
    }
}

void desktop_init(void) {
    fb_init();
    mouse_init();
    event_init();
    wm_init();
    wallpaper_init();
}

void desktop_run(void) {
    u32 last_tick = 0;

    while (1) {
        /* Wait for next frame (~100fps = every 5 ticks at 500Hz) */
        u32 now = timer_get_ticks();
        if (now - last_tick < 5) {
            __asm__ volatile("hlt");
            continue;
        }
        last_tick = now;

        /* Poll input devices */
        poll_input();

        /* Dispatch events to window manager */
        event_t evt;
        while (event_pop(&evt)) {
            wm_handle_event(&evt);
        }

        /* Compose frame */
        fb_fill_rect(0, 0, FB_WIDTH, FB_HEIGHT, DESKTOP_BG);
        wm_compose();
        draw_cursor();
        fb_swap();
    }
}
