/*
 * event.c - GUI event system
 *
 * Simple ring buffer for GUI events.
 */

#include "event.h"
#include "string.h"

#define EVENT_QUEUE_SIZE 256

static event_t event_queue[EVENT_QUEUE_SIZE];
static volatile u32 evt_head = 0;
static volatile u32 evt_tail = 0;

void event_init(void) {
    evt_head = 0;
    evt_tail = 0;
}

void event_push(const event_t *evt) {
    u32 next = (evt_head + 1) % EVENT_QUEUE_SIZE;
    if (next == evt_tail) return;  /* Queue full, drop event */
    event_queue[evt_head] = *evt;
    evt_head = next;
}

int event_pop(event_t *evt) {
    if (evt_head == evt_tail) return 0;
    *evt = event_queue[evt_tail];
    evt_tail = (evt_tail + 1) % EVENT_QUEUE_SIZE;
    return 1;
}

int event_has_events(void) {
    return evt_head != evt_tail;
}
