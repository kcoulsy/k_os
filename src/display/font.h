/*
 * font.h - 8x16 bitmap font renderer
 *
 * Classic VGA/PC bitmap font for rendering text on pixel framebuffers.
 */

#ifndef FONT_H
#define FONT_H

#include "types.h"

#define FONT_WIDTH  8
#define FONT_HEIGHT 16

/* Draw a single character to a pixel buffer.
 * buf_pitch = bytes per row of the destination buffer. */
void font_draw_char(u32 *buf, u32 buf_pitch, int x, int y,
                    char c, u32 fg, u32 bg);

/* Draw a null-terminated string */
void font_draw_string(u32 *buf, u32 buf_pitch, int x, int y,
                      const char *str, u32 fg, u32 bg);

#endif
