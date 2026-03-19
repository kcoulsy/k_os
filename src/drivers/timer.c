/*
 * timer.c - PIT driver
 *
 * IRQ 0 fires on every tick. Our handler increments a counter.
 * That's it for now — later we can use this for scheduling,
 * sleep(), and time-of-day tracking.
 */

#include "timer.h"
#include "port.h"
#include "pic.h"

/* PIT I/O ports */
#define PIT_CHANNEL0  0x40
#define PIT_CMD       0x43

/* PIT base frequency */
#define PIT_FREQ      1193182

/* Target frequency (ticks per second) */
#define TARGET_HZ     500

static volatile u32 ticks = 0;

/* Called from irq_handler in idt.c on every IRQ 0 */
void timer_tick(void) {
    ticks++;
}

void timer_init(void) {
    u16 divisor = PIT_FREQ / TARGET_HZ;

    /* Command byte: channel 0, lobyte/hibyte, rate generator (mode 2) */
    outb(PIT_CMD, 0x36);

    /* Send divisor as two bytes (low then high) */
    outb(PIT_CHANNEL0, (u8)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (u8)((divisor >> 8) & 0xFF));
}

u32 timer_get_ticks(void) {
    return ticks;
}
