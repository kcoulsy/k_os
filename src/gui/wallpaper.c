/*
 * wallpaper.c - Desktop wallpaper
 *
 * Generates a procedural gradient wallpaper that is rendered once at
 * boot time into a pixel buffer, then blitted each frame by the compositor.
 * This costs zero bytes of embedded image data.
 */

#include "wallpaper.h"
#include "framebuffer.h"
#include "vmm.h"
#include "pmm.h"
#include "paging.h"

static image_t wallpaper;
static int wallpaper_ready;

/*
 * Generate a diagonal gradient from top-left to bottom-right.
 * Top-left:     dark blue-purple  (0x18, 0x18, 0x3A)
 * Bottom-right: teal-blue         (0x20, 0x60, 0x80)
 *
 * A subtle diamond highlight is added in the upper third for depth.
 */
static void generate_gradient(void) {
    u32 w = wallpaper.width;
    u32 h = wallpaper.height;

    for (u32 y = 0; y < h; y++) {
        for (u32 x = 0; x < w; x++) {
            /* Diagonal blend factor: 0..255 based on position */
            u32 t = (x * 128 / w) + (y * 128 / h);  /* 0..255 */
            if (t > 255) t = 255;

            /* Interpolate between two colors */
            u8 r = 0x18 + (u8)(((0x20 - 0x18) * t) / 255);
            u8 g = 0x18 + (u8)(((0x60 - 0x18) * t) / 255);
            u8 b = 0x3A + (u8)(((0x80 - 0x3A) * t) / 255);

            /* Subtle highlight: brighten pixels near upper-center */
            int cx = (int)w / 2;
            int cy = (int)h / 3;
            int dx = (int)x - cx;
            int dy = (int)y - cy;
            int dist_sq = dx * dx + dy * dy;
            int radius_sq = (int)(w * w / 9);
            if (dist_sq < radius_sq) {
                /* Lighten proportional to how close to center */
                u32 lift = (u32)(25 * (radius_sq - dist_sq) / radius_sq);
                u32 nr = r + lift; if (nr > 255) nr = 255; r = (u8)nr;
                u32 ng = g + lift; if (ng > 255) ng = 255; g = (u8)ng;
                u32 nb = b + lift; if (nb > 255) nb = 255; b = (u8)nb;
            }

            wallpaper.pixels[y * w + x] = fb_rgb(r, g, b);
        }
    }
}

void wallpaper_init(void) {
    u32 w = (u32)FB_WIDTH;
    u32 h = (u32)FB_HEIGHT;

    /* Allocate pixel buffer from kernel virtual memory */
    u32 size = w * h * sizeof(u32);
    u32 pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    u32 *buf = (u32 *)vmm_alloc_and_map(pages, PAGE_PRESENT | PAGE_RW);
    if (!buf) return;

    wallpaper.width = w;
    wallpaper.height = h;
    wallpaper.pixels = buf;
    wallpaper.has_alpha = 0;

    generate_gradient();
    wallpaper_ready = 1;
}

const image_t *wallpaper_get(void) {
    return wallpaper_ready ? &wallpaper : NULL;
}
