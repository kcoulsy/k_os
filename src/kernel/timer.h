/*
 * timer.h - Programmable Interval Timer (PIT)
 *
 * The PIT (Intel 8253/8254) generates periodic interrupts on IRQ 0.
 * We program it to fire ~100 times per second (100 Hz), giving us
 * a 10ms system tick. This is the kernel's heartbeat.
 *
 * The PIT runs at 1,193,182 Hz. We set a divisor to control how
 * often it fires: frequency = 1193182 / divisor.
 * For 100 Hz: divisor = 1193182 / 100 = 11932.
 */

#ifndef TIMER_H
#define TIMER_H

#include "types.h"

/* Initialize the PIT to fire at ~100 Hz */
void timer_init(void);

/* Called by the IRQ handler on each timer tick */
void timer_tick(void);

/* Get the number of ticks since boot */
u32 timer_get_ticks(void);

#endif
