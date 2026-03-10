/*
 * port.h - x86 I/O port access
 *
 * On x86, hardware devices are accessed through I/O ports using
 * the `in` and `out` instructions. These are the C wrappers.
 *
 * Common ports we use:
 *   0x20-0x21  PIC1 (master) command/data
 *   0x40-0x43  PIT (Programmable Interval Timer)
 *   0x60       Keyboard data
 *   0x64       Keyboard status/command
 *   0xA0-0xA1  PIC2 (slave) command/data
 */

#ifndef PORT_H
#define PORT_H

#include "types.h"

/* Read a byte from an I/O port */
static inline u8 inb(u16 port) {
    u8 result;
    __asm__ volatile("inb %1, %0" : "=a"(result) : "Nd"(port));
    return result;
}

/* Write a byte to an I/O port */
static inline void outb(u16 port, u8 data) {
    __asm__ volatile("outb %0, %1" : : "a"(data), "Nd"(port));
}

/* Read a word (16-bit) from an I/O port */
static inline u16 inw(u16 port) {
    u16 result;
    __asm__ volatile("inw %1, %0" : "=a"(result) : "Nd"(port));
    return result;
}

/* Write a word (16-bit) to an I/O port */
static inline void outw(u16 port, u16 data) {
    __asm__ volatile("outw %0, %1" : : "a"(data), "Nd"(port));
}

/* Brief delay — some old hardware needs a pause between I/O operations.
 * Writing to port 0x80 (POST code port) is a common trick. */
static inline void io_wait(void) {
    __asm__ volatile("outb %%al, $0x80" : : "a"(0));
}

#endif
