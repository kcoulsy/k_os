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
static u32 *fb_back;        /* back buffer (in kernel heap, always 32bpp) */
static u32 fb_hw_pitch;     /* hardware bytes per scanline */
static u32 fb_back_pitch;   /* back buffer bytes per scanline (width * 4) */
static u32 fb_phys;         /* physical address of framebuffer */
static u32 fb_hw_size;      /* total hardware framebuffer size in bytes */
static u32 fb_back_size;    /* total back buffer size in bytes */
static u32 fb_bpp;          /* hardware bytes per pixel (3 or 4) */
u32 fb_width;               /* actual width from VBE */
u32 fb_height;              /* actual height from VBE */

void fb_init(void) {
    /* Read mode info from virtual 0xC0000500 (bootloader put it at phys 0x500) */
    volatile vbe_mode_info_t *info = (volatile vbe_mode_info_t *)0xC0000500;

    fb_phys = info->framebuffer;
    fb_hw_pitch = info->pitch;
    fb_width = info->width;
    fb_height = info->height;
    fb_bpp = info->bpp / 8;           /* hardware bytes per pixel (3 or 4) */
    fb_hw_size = fb_hw_pitch * fb_height;

    /* Back buffer is always 32bpp for simple u32 pixel operations */
    fb_back_pitch = fb_width * 4;
    fb_back_size = fb_back_pitch * fb_height;

    /* Map hardware framebuffer into kernel space at FB_VIRT_BASE */
    u32 hw_pages = (fb_hw_size + PAGE_SIZE - 1) / PAGE_SIZE;
    for (u32 i = 0; i < hw_pages; i++) {
        paging_map_page(
            FB_VIRT_BASE + i * PAGE_SIZE,
            fb_phys + i * PAGE_SIZE,
            PAGE_PRESENT | PAGE_RW | PAGE_PWT | PAGE_PCD
        );
    }
    fb_real = (u32 *)FB_VIRT_BASE;

    /* Allocate 32bpp back buffer from kernel heap */
    u32 back_pages = (fb_back_size + PAGE_SIZE - 1) / PAGE_SIZE;
    fb_back = (u32 *)vmm_alloc_and_map(back_pages, PAGE_PRESENT | PAGE_RW);

    /* Clear both buffers to black */
    memset(fb_back, 0, fb_back_size);
    memset((void *)fb_real, 0, fb_hw_size);
}

void fb_put_pixel(int x, int y, u32 color) {
    if (x < 0 || x >= FB_WIDTH || y < 0 || y >= FB_HEIGHT)
        return;
    u32 *row = (u32 *)((u8 *)fb_back + y * fb_back_pitch);
    row[x] = color;
}

void fb_fill_rect(int x, int y, int w, int h, u32 color) {
    /* Clip to screen */
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > FB_WIDTH ? FB_WIDTH : (x + w);
    int y1 = (y + h) > FB_HEIGHT ? FB_HEIGHT : (y + h);
    if (x0 >= x1 || y0 >= y1) return;

    for (int row = y0; row < y1; row++) {
        u32 *line = (u32 *)((u8 *)fb_back + row * fb_back_pitch) + x0;
        /* Use rep stosl for fast u32 fill */
        u32 count = (u32)(x1 - x0);
        __asm__ volatile(
            "cld\n\t"
            "rep stosl"
            : "+D"(line), "+c"(count)
            : "a"(color)
            : "memory"
        );
    }
}

void fb_blit(int x, int y, int w, int h, const u32 *pixels) {
    /* Clip source rect to screen bounds */
    int src_x0 = 0, src_y0 = 0;
    int dst_x = x, dst_y = y;
    int blit_w = w, blit_h = h;

    if (dst_x < 0) { src_x0 = -dst_x; blit_w += dst_x; dst_x = 0; }
    if (dst_y < 0) { src_y0 = -dst_y; blit_h += dst_y; dst_y = 0; }
    if (dst_x + blit_w > FB_WIDTH) blit_w = FB_WIDTH - dst_x;
    if (dst_y + blit_h > FB_HEIGHT) blit_h = FB_HEIGHT - dst_y;
    if (blit_w <= 0 || blit_h <= 0) return;

    for (int row = 0; row < blit_h; row++) {
        u32 *dst = (u32 *)((u8 *)fb_back + (dst_y + row) * fb_back_pitch) + dst_x;
        const u32 *src = pixels + (src_y0 + row) * w + src_x0;
        memcpy(dst, src, blit_w * sizeof(u32));
    }
}

/*
 * Convert a row of 32bpp pixels to 24bpp into a regular-memory buffer.
 * We NEVER write byte-by-byte directly to the MMIO framebuffer because
 * each uncached write is extremely slow.  Instead we build the 24bpp row
 * in this fast buffer and then memcpy() it to MMIO in one shot.
 */
static u8 row_buf[4096 * 3] __attribute__((aligned(4)));  /* up to 4096 px wide */

static void row_32to24(u8 *dst, const u32 *src, int count) {
    for (int i = 0; i < count; i++) {
        u32 px = src[i];
        *dst++ = (u8)(px);          /* blue  */
        *dst++ = (u8)(px >> 8);     /* green */
        *dst++ = (u8)(px >> 16);    /* red   */
    }
}

void fb_swap(void) {
    if (fb_bpp == 4) {
        /* 32bpp: direct copy, back buffer layout matches hardware */
        for (u32 row = 0; row < fb_height; row++) {
            const u32 *src = (const u32 *)((u8 *)fb_back + row * fb_back_pitch);
            u32 *dst = (u32 *)((u8 *)fb_real + row * fb_hw_pitch);
            memcpy(dst, src, fb_width * 4);
        }
    } else {
        /* 24bpp: convert to fast buffer first, then single memcpy to MMIO */
        for (u32 row = 0; row < fb_height; row++) {
            const u32 *src = (const u32 *)((u8 *)fb_back + row * fb_back_pitch);
            u8 *dst = (u8 *)fb_real + row * fb_hw_pitch;
            row_32to24(row_buf, src, fb_width);
            memcpy(dst, row_buf, fb_width * 3);
        }
    }
}

void fb_swap_rect(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FB_WIDTH) w = FB_WIDTH - x;
    if (y + h > FB_HEIGHT) h = FB_HEIGHT - y;
    if (w <= 0 || h <= 0) return;

    if (fb_bpp == 4) {
        for (int row = 0; row < h; row++) {
            u32 *dst = (u32 *)((u8 *)fb_real + (y + row) * fb_hw_pitch) + x;
            const u32 *src = (const u32 *)((u8 *)fb_back + (y + row) * fb_back_pitch) + x;
            memcpy(dst, src, w * sizeof(u32));
        }
    } else {
        for (int row = 0; row < h; row++) {
            u8 *dst = (u8 *)fb_real + (y + row) * fb_hw_pitch + x * 3;
            const u32 *src = (const u32 *)((u8 *)fb_back + (y + row) * fb_back_pitch) + x;
            row_32to24(row_buf, src, w);
            memcpy(dst, row_buf, w * 3);
        }
    }
}

u32 *fb_get_backbuffer(void) {
    return fb_back;
}

u32 fb_get_pitch(void) {
    return fb_back_pitch;
}

u32 fb_get_bpp(void) {
    return fb_bpp;
}
