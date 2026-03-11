/*
 * framebuffer.c - VBE linear framebuffer driver
 *
 * Reads VBE mode info from 0xC0000500 (physical 0x500, set by bootloader),
 * maps the framebuffer into kernel space, and provides drawing primitives.
 * Uses a double buffer to avoid tearing.
 */

#include "framebuffer.h"
#include "paging.h"
#include "pmm.h"
#include "memory.h"
#include "vmm.h"
#include "string.h"

/* VBE mode info block layout (partial - only what we need) */
typedef struct {
    u16 attributes;
    u8  win_a, win_b;
    u16 granularity;
    u16 win_size;
    u16 seg_a, seg_b;
    u32 real_mode_func_ptr;
    u16 pitch;          /* bytes per scanline */
    u16 width;          /* horizontal resolution */
    u16 height;         /* vertical resolution */
    u8  char_w, char_h;
    u8  planes;
    u8  bpp;            /* bits per pixel */
    u8  banks;
    u8  memory_model;
    u8  bank_size;
    u8  image_pages;
    u8  reserved0;
    u8  red_mask, red_pos;
    u8  green_mask, green_pos;
    u8  blue_mask, blue_pos;
    u8  rsv_mask, rsv_pos;
    u8  direct_color;
    u32 framebuffer;    /* physical address of framebuffer */
    u32 off_screen_mem;
    u16 off_screen_size;
} __attribute__((packed)) vbe_mode_info_t;

static u32 *fb_real;        /* mapped framebuffer (MMIO) */
static u32 *fb_back;        /* back buffer (in kernel heap) */
static u32 fb_pitch;        /* bytes per scanline */
static u32 fb_phys;         /* physical address of framebuffer */
static u32 fb_size;         /* total framebuffer size in bytes */

void fb_init(void) {
    /* Read mode info from virtual 0xC0000500 (bootloader put it at phys 0x500) */
    volatile vbe_mode_info_t *info = (volatile vbe_mode_info_t *)0xC0000500;

    fb_phys = info->framebuffer;
    fb_pitch = info->pitch;
    fb_size = fb_pitch * FB_HEIGHT;

    /* Map framebuffer into kernel space at FB_VIRT_BASE
     * 1024*768*4 = 3145728 bytes = 768 pages */
    u32 num_pages = (fb_size + PAGE_SIZE - 1) / PAGE_SIZE;
    for (u32 i = 0; i < num_pages; i++) {
        paging_map_page(
            FB_VIRT_BASE + i * PAGE_SIZE,
            fb_phys + i * PAGE_SIZE,
            PAGE_PRESENT | PAGE_RW | PAGE_PWT | PAGE_PCD
        );
    }
    fb_real = (u32 *)FB_VIRT_BASE;

    /* Allocate back buffer from kernel heap (768 pages) */
    fb_back = (u32 *)vmm_alloc_and_map(num_pages, PAGE_PRESENT | PAGE_RW);

    /* Clear both buffers to black */
    memset(fb_back, 0, fb_size);
    memset((void *)fb_real, 0, fb_size);
}

void fb_put_pixel(int x, int y, u32 color) {
    if (x < 0 || x >= FB_WIDTH || y < 0 || y >= FB_HEIGHT)
        return;
    /* pitch is in bytes, we work with u32 pointers */
    u32 *row = (u32 *)((u8 *)fb_back + y * fb_pitch);
    row[x] = color;
}

void fb_fill_rect(int x, int y, int w, int h, u32 color) {
    /* Clip to screen */
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > FB_WIDTH ? FB_WIDTH : (x + w);
    int y1 = (y + h) > FB_HEIGHT ? FB_HEIGHT : (y + h);

    for (int row = y0; row < y1; row++) {
        u32 *line = (u32 *)((u8 *)fb_back + row * fb_pitch);
        for (int col = x0; col < x1; col++) {
            line[col] = color;
        }
    }
}

void fb_blit(int x, int y, int w, int h, const u32 *pixels) {
    for (int row = 0; row < h; row++) {
        int sy = y + row;
        if (sy < 0 || sy >= FB_HEIGHT) continue;
        u32 *dst = (u32 *)((u8 *)fb_back + sy * fb_pitch);
        for (int col = 0; col < w; col++) {
            int sx = x + col;
            if (sx < 0 || sx >= FB_WIDTH) continue;
            dst[sx] = pixels[row * w + col];
        }
    }
}

void fb_swap(void) {
    memcpy((void *)fb_real, fb_back, fb_size);
}

u32 *fb_get_backbuffer(void) {
    return fb_back;
}

u32 fb_get_pitch(void) {
    return fb_pitch;
}
