/*
 * desktop.h - Desktop compositor and main GUI loop
 */

#ifndef DESKTOP_H
#define DESKTOP_H

/* Initialize the desktop (framebuffer, mouse, event system, window manager) */
void desktop_init(void);

/* Run the desktop main loop (does not return) */
void desktop_run(void);

#endif
