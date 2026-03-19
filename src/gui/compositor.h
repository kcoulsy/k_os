/*
 * compositor.h - Desktop compositor
 *
 * Renders one frame: polls input, dispatches events,
 * composites all windows, and swaps buffers.
 */

#ifndef COMPOSITOR_H
#define COMPOSITOR_H

/* Render a single frame (poll input, compose, swap). */
void compositor_frame(void);

#endif
