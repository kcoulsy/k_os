/*
 * wallpaper.h - Desktop wallpaper
 *
 * Generates a procedural gradient wallpaper at boot time.
 * Can also decode a TGA image if one is embedded.
 */

#ifndef WALLPAPER_H
#define WALLPAPER_H

#include "image.h"

/* Initialize the wallpaper (call after fb_init) */
void wallpaper_init(void);

/* Get the wallpaper image for blitting */
const image_t *wallpaper_get(void);

#endif
