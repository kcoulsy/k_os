/*
 * image.c - TGA image decoder and blitting
 */

#include "image.h"
#include "framebuffer.h"
#include "string.h"

/* TGA header (18 bytes) */
typedef struct {
    u8  id_length;
    u8  colormap_type;
    u8  image_type;       /* 2 = uncompressed true-color, 10 = RLE true-color */
    u16 cm_first;
    u16 cm_length;
    u8  cm_entry_size;
    u16 x_origin;
    u16 y_origin;
    u16 width;
    u16 height;
    u8  pixel_depth;      /* 24 or 32 */
    u8  image_descriptor; /* bit 5: top-to-bottom flag */
} __attribute__((packed)) tga_header_t;

#define TGA_HEADER_SIZE 18

/* Read a single pixel from the data stream, advance pointer */
static inline u32 read_pixel(const u8 **p, int bpp32) {
    u8 b = (*p)[0];
    u8 g = (*p)[1];
    u8 r = (*p)[2];
    if (bpp32) {
        u8 a = (*p)[3];
        *p += 4;
        return ((u32)a << 24) | fb_rgb(r, g, b);
    }
    *p += 3;
    return (0xFFu << 24) | fb_rgb(r, g, b);
}

int image_tga_info(const u8 *data, u32 len, u32 *w, u32 *h, u8 *has_alpha) {
    if (!data || len < TGA_HEADER_SIZE) return -1;
    const tga_header_t *hdr = (const tga_header_t *)data;

    if (hdr->colormap_type != 0) return -1;
    if (hdr->image_type != 2 && hdr->image_type != 10) return -1;
    if (hdr->pixel_depth != 24 && hdr->pixel_depth != 32) return -1;

    if (w) *w = hdr->width;
    if (h) *h = hdr->height;
    if (has_alpha) *has_alpha = (hdr->pixel_depth == 32) ? 1 : 0;
    return 0;
}

int image_tga_decode(const u8 *data, u32 len, image_t *out) {
    if (!data || len < TGA_HEADER_SIZE || !out || !out->pixels) return -1;

    const tga_header_t *hdr = (const tga_header_t *)data;
    if (hdr->colormap_type != 0) return -1;
    if (hdr->image_type != 2 && hdr->image_type != 10) return -1;
    if (hdr->pixel_depth != 24 && hdr->pixel_depth != 32) return -1;

    u32 w = hdr->width;
    u32 h = hdr->height;
    int bpp32 = (hdr->pixel_depth == 32);
    int top_to_bottom = (hdr->image_descriptor >> 5) & 1;

    out->width = w;
    out->height = h;
    out->has_alpha = bpp32 ? 1 : 0;

    const u8 *p = data + TGA_HEADER_SIZE + hdr->id_length;
    const u8 *end = data + len;

    if (hdr->image_type == 2) {
        /* Uncompressed */
        for (u32 y = 0; y < h; y++) {
            u32 row = top_to_bottom ? y : (h - 1 - y);
            u32 *dst = out->pixels + row * w;
            for (u32 x = 0; x < w; x++) {
                if (p + (bpp32 ? 4 : 3) > end) return -1;
                dst[x] = read_pixel(&p, bpp32);
            }
        }
    } else {
        /* RLE compressed (type 10) */
        u32 x = 0, y = 0;
        while (y < h) {
            if (p >= end) return -1;
            u8 packet = *p++;
            u32 count = (packet & 0x7F) + 1;

            if (packet & 0x80) {
                /* Run-length packet: one pixel repeated */
                if (p + (bpp32 ? 4 : 3) > end) return -1;
                u32 pixel = read_pixel(&p, bpp32);
                for (u32 i = 0; i < count; i++) {
                    u32 row = top_to_bottom ? y : (h - 1 - y);
                    out->pixels[row * w + x] = pixel;
                    x++;
                    if (x >= w) { x = 0; y++; }
                }
            } else {
                /* Raw packet: count literal pixels */
                for (u32 i = 0; i < count; i++) {
                    if (p + (bpp32 ? 4 : 3) > end) return -1;
                    u32 row = top_to_bottom ? y : (h - 1 - y);
                    out->pixels[row * w + x] = read_pixel(&p, bpp32);
                    x++;
                    if (x >= w) { x = 0; y++; }
                }
            }
        }
    }

    return 0;
}

/* Clipping helper: compute blit region. Returns 0 if nothing to draw. */
static int clip_blit(int dx, int dy, int img_w, int img_h,
                     int dst_w, int dst_h,
                     int *sx0, int *sy0, int *bw, int *bh,
                     int *dx0, int *dy0) {
    *sx0 = 0; *sy0 = 0;
    *dx0 = dx; *dy0 = dy;
    *bw = img_w; *bh = img_h;

    if (*dx0 < 0) { *sx0 = -*dx0; *bw += *dx0; *dx0 = 0; }
    if (*dy0 < 0) { *sy0 = -*dy0; *bh += *dy0; *dy0 = 0; }
    if (*dx0 + *bw > dst_w) *bw = dst_w - *dx0;
    if (*dy0 + *bh > dst_h) *bh = dst_h - *dy0;
    return (*bw > 0 && *bh > 0);
}

void image_blit(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                int dx, int dy, const image_t *img) {
    int sx0, sy0, bw, bh, dx0, dy0;
    if (!clip_blit(dx, dy, img->width, img->height, dst_w, dst_h,
                   &sx0, &sy0, &bw, &bh, &dx0, &dy0))
        return;

    for (int row = 0; row < bh; row++) {
        u32 *d = (u32 *)((u8 *)dst + (dy0 + row) * dst_pitch) + dx0;
        const u32 *s = img->pixels + (sy0 + row) * img->width + sx0;
        memcpy(d, s, bw * sizeof(u32));
    }
}

void image_blit_alpha(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                      int dx, int dy, const image_t *img) {
    int sx0, sy0, bw, bh, dx0, dy0;
    if (!clip_blit(dx, dy, img->width, img->height, dst_w, dst_h,
                   &sx0, &sy0, &bw, &bh, &dx0, &dy0))
        return;

    for (int row = 0; row < bh; row++) {
        u32 *d = (u32 *)((u8 *)dst + (dy0 + row) * dst_pitch) + dx0;
        const u32 *s = img->pixels + (sy0 + row) * img->width + sx0;
        for (int col = 0; col < bw; col++) {
            u32 sp = s[col];
            u8 a = (sp >> 24) & 0xFF;
            if (a == 0xFF) {
                d[col] = sp;
            } else if (a > 0) {
                u32 dp = d[col];
                u8 inv = 255 - a;
                u8 r = ((sp >> 16 & 0xFF) * a + (dp >> 16 & 0xFF) * inv) / 255;
                u8 g = ((sp >> 8  & 0xFF) * a + (dp >> 8  & 0xFF) * inv) / 255;
                u8 b = ((sp       & 0xFF) * a + (dp       & 0xFF) * inv) / 255;
                d[col] = fb_rgb(r, g, b);
            }
        }
    }
}

void image_blit_colorkey(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                         int dx, int dy, const image_t *img, u32 key) {
    int sx0, sy0, bw, bh, dx0, dy0;
    if (!clip_blit(dx, dy, img->width, img->height, dst_w, dst_h,
                   &sx0, &sy0, &bw, &bh, &dx0, &dy0))
        return;

    for (int row = 0; row < bh; row++) {
        u32 *d = (u32 *)((u8 *)dst + (dy0 + row) * dst_pitch) + dx0;
        const u32 *s = img->pixels + (sy0 + row) * img->width + sx0;
        for (int col = 0; col < bw; col++) {
            u32 px = s[col] & 0x00FFFFFF;  /* ignore alpha for comparison */
            if (px != key)
                d[col] = s[col];
        }
    }
}
