/*
 * start_icon.h - Embedded start menu button icon (16x16 pixels)
 *
 * A stylized "K" logo for the k_os start button.
 * Pixel data stored as u32 in fb_rgb() format (R<<16 | G<<8 | B).
 * 0x00000000 = transparent (use for alpha blending).
 */

#ifndef START_ICON_H
#define START_ICON_H

#include "types.h"

#define START_ICON_W 16
#define START_ICON_H 16

/*
 * 16x16 "K" logo icon.
 * Color scheme: bright white/cyan K on transparent background.
 * T = transparent (0), W = white (0xFFFFFF), C = cyan accent (0x40C0E0)
 */
static const u32 start_icon_data[16 * 16] = {
    /* Row  0 */ 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    /* Row  1 */ 0,0,0x40C0E0,0x40C0E0,0,0,0,0,0,0,0x40C0E0,0x40C0E0,0,0,0,0,0,
    /* Row  2 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,
    /* Row  3 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,
    /* Row  4 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,
    /* Row  5 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,0,
    /* Row  6 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,0,0,
    /* Row  7 */ 0,0,0x40C0E0,0xFFFFFF,0xFFFFFF,0xFFFFFF,0x40C0E0,0,0,0,0,0,0,0,0,0,
    /* Row  8 */ 0,0,0x40C0E0,0xFFFFFF,0xFFFFFF,0xFFFFFF,0x40C0E0,0,0,0,0,0,0,0,0,0,
    /* Row  9 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,0,0,
    /* Row 10 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,0,
    /* Row 11 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,0,
    /* Row 12 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,0,
    /* Row 13 */ 0,0,0x40C0E0,0xFFFFFF,0x40C0E0,0,0,0,0,0x40C0E0,0xFFFFFF,0,0,0,0,0,
    /* Row 14 */ 0,0,0x40C0E0,0x40C0E0,0,0,0,0,0,0,0x40C0E0,0x40C0E0,0,0,0,0,
    /* Row 15 */ 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
};

#endif
