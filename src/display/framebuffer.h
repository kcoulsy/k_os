/*
 * framebuffer.h - VBE linear framebuffer driver
 *
 * Provides pixel-level access to a VBE framebuffer set up by the bootloader.
 * The VBE mode info block is stored at physical 0x500 by the bootloader.
 */

#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include "types.h"

/* Screen dimensions (set by fb_init from VBE mode info) */
extern u32 fb_width;
extern u32 fb_height;
#define FB_WIDTH    ((int)fb_width)
#define FB_HEIGHT   ((int)fb_height)

/* Where we map the framebuffer in virtual memory */
#define FB_VIRT_BASE    0xD0000000

/* Pack RGB into a 32-bit pixel (BGRX format, typical VBE) */
static inline u32 fb_rgb(u8 r, u8 g, u8 b) {
    return (u32)r << 16 | (u32)g << 8 | (u32)b;
}

/* Initialize the framebuffer driver */
void fb_init(void);

/* Put a single pixel */
void fb_put_pixel(int x, int y, u32 color);

/* Fill a rectangle */
void fb_fill_rect(int x, int y, int w, int h, u32 color);

/* Blit a pixel buffer to the back buffer */
void fb_blit(int x, int y, int w, int h, const u32 *pixels);

/* Copy the back buffer to the real framebuffer */
void fb_swap(void);

/* Copy only a region of the back buffer to the real framebuffer */
void fb_swap_rect(int x, int y, int w, int h);

/* Get the back buffer pointer (for direct drawing) */
u32 *fb_get_backbuffer(void);

/* Get the back buffer pitch (bytes per scanline, always width*4) */
u32 fb_get_pitch(void);

/* Get the hardware bytes per pixel (3 or 4) */
u32 fb_get_bpp(void);

#endif
