/*
 * start_icon.h - Embedded start menu button icon (16x16 pixels)
 *
 * A stylized "K" logo for the k_os start button.
 * Pixel data stored as u32 in fb_rgb() format (R<<16 | G<<8 | B).
 * 0x00000000 = transparent (use color-key blitting).
 */

#ifndef START_ICON_HDR
#define START_ICON_HDR

#include "types.h"

#define START_ICON_W 16
#define START_ICON_H 16

#define T 0
#define C 0x0040C0E0
#define W 0x00FFFFFF

static const u32 start_icon_data[START_ICON_W * START_ICON_H] = {
    T,T,T,T,T,T,T,T,T,T,T,T,T,T,T,T,
    T,T,C,C,T,T,T,T,T,T,C,C,T,T,T,T,
    T,T,C,W,C,T,T,T,T,C,W,T,T,T,T,T,
    T,T,C,W,C,T,T,T,C,W,T,T,T,T,T,T,
    T,T,C,W,C,T,T,C,W,T,T,T,T,T,T,T,
    T,T,C,W,C,T,C,W,T,T,T,T,T,T,T,T,
    T,T,C,W,C,C,W,T,T,T,T,T,T,T,T,T,
    T,T,C,W,W,W,C,T,T,T,T,T,T,T,T,T,
    T,T,C,W,W,W,C,T,T,T,T,T,T,T,T,T,
    T,T,C,W,C,C,W,T,T,T,T,T,T,T,T,T,
    T,T,C,W,C,T,C,W,T,T,T,T,T,T,T,T,
    T,T,C,W,C,T,T,C,W,T,T,T,T,T,T,T,
    T,T,C,W,C,T,T,T,C,W,T,T,T,T,T,T,
    T,T,C,W,C,T,T,T,T,C,W,T,T,T,T,T,
    T,T,C,C,T,T,T,T,T,T,C,C,T,T,T,T,
    T,T,T,T,T,T,T,T,T,T,T,T,T,T,T,T,
};

#undef T
#undef C
#undef W

#endif
