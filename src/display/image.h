/*
 * image.h - TGA image decoder and blitting
 *
 * Supports uncompressed (type 2) and RLE-compressed (type 10) TGA images,
 * both 24-bit and 32-bit (with alpha). Pixel data stored as u32 in the
 * same BGRX format as the framebuffer, with alpha in the high byte.
 */

#ifndef IMAGE_H
#define IMAGE_H

#include "types.h"

/* Decoded image: always 32-bit pixels, row-major, top-to-bottom */
typedef struct {
    u32  width;
    u32  height;
    u32 *pixels;    /* caller-provided buffer, width*height entries */
    u8   has_alpha;
} image_t;

/*
 * Read TGA dimensions without decoding.
 * Returns 0 on success, -1 on invalid/unsupported format.
 */
int image_tga_info(const u8 *data, u32 len, u32 *w, u32 *h, u8 *has_alpha);

/*
 * Decode a TGA image from raw bytes.
 * out->pixels must point to a buffer of at least width*height u32 values.
 * Call image_tga_info() first if you need to know the size.
 * Returns 0 on success, -1 on error.
 */
int image_tga_decode(const u8 *data, u32 len, image_t *out);

/*
 * Blit image to a u32 buffer (framebuffer backbuffer or window backbuffer).
 * Opaque copy with destination clipping.
 *   dst       - destination pixel buffer
 *   dst_pitch - destination bytes per scanline
 *   dst_w/h   - destination buffer dimensions (for clipping)
 *   dx, dy    - destination position
 */
void image_blit(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                int dx, int dy, const image_t *img);

/*
 * Blit with per-pixel alpha blending.
 * Alpha 0xFF = fully opaque, 0x00 = fully transparent.
 */
void image_blit_alpha(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                      int dx, int dy, const image_t *img);

/*
 * Blit with color-key transparency. Pixels matching 'key' are skipped.
 */
void image_blit_colorkey(u32 *dst, u32 dst_pitch, int dst_w, int dst_h,
                         int dx, int dy, const image_t *img, u32 key);

#endif
