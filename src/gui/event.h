/*
 * event.h - GUI event system
 *
 * Ring buffer of input events, polled by the main GUI loop.
 */

#ifndef EVENT_H
#define EVENT_H

#include "types.h"

/* Event types */
#define EVT_KEY_PRESS     1
#define EVT_KEY_RELEASE   2
#define EVT_MOUSE_MOVE    3
#define EVT_MOUSE_BUTTON  4

typedef struct {
    u8 type;
    union {
        struct { char key; u8 modifiers; } key;
        struct { s32 x, y; u8 buttons; } mouse;
    };
} event_t;

/* Initialize the event system */
void event_init(void);

/* Push an event (called from IRQ handlers) */
void event_push(const event_t *evt);

/* Pop an event. Returns 1 if an event was available, 0 if queue empty. */
int event_pop(event_t *evt);

/* Check if events are available */
int event_has_events(void);

#endif
