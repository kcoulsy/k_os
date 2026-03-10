/*
 * pic.c - 8259 PIC initialization and remapping
 *
 * The remapping sequence is a dance of ICW (Initialization Command Words)
 * sent to the master and slave PIC ports. The PIC was designed in the
 * 1970s, so the protocol is arcane but well-documented.
 *
 * ICW1: Start init sequence, tell PIC that ICW4 is needed
 * ICW2: Set the vector offset (where IRQs map to in the IDT)
 * ICW3: Tell master/slave how they're wired together
 * ICW4: Set 8086 mode (as opposed to 8080 mode)
 */

#include "pic.h"
#include "port.h"

/* PIC I/O ports */
#define PIC1_CMD   0x20
#define PIC1_DATA  0x21
#define PIC2_CMD   0xA0
#define PIC2_DATA  0xA1

/* PIC commands */
#define ICW1_INIT  0x11   /* Init + ICW4 needed */
#define ICW4_8086  0x01   /* 8086/88 mode */
#define PIC_EOI    0x20   /* End of Interrupt */

void pic_init(void) {
    /* ICW1: start init sequence on both PICs */
    outb(PIC1_CMD, ICW1_INIT);
    io_wait();
    outb(PIC2_CMD, ICW1_INIT);
    io_wait();

    /* ICW2: set vector offsets */
    outb(PIC1_DATA, PIC1_OFFSET);  /* Master: IRQ 0-7 -> vectors 32-39 */
    io_wait();
    outb(PIC2_DATA, PIC2_OFFSET);  /* Slave:  IRQ 8-15 -> vectors 40-47 */
    io_wait();

    /* ICW3: tell master that slave is on IRQ 2 (bit 2 = 0x04) */
    outb(PIC1_DATA, 0x04);
    io_wait();
    /* ICW3: tell slave its cascade identity (IRQ 2) */
    outb(PIC2_DATA, 0x02);
    io_wait();

    /* ICW4: 8086 mode */
    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    /* Restore masks — but unmask IRQ 0 (timer) and IRQ 1 (keyboard).
     * Mask = 1 means DISABLED, 0 means ENABLED.
     * 0xFC = 11111100 -> IRQ 0 and IRQ 1 enabled, rest disabled */
    outb(PIC1_DATA, 0xFC);
    outb(PIC2_DATA, 0xFF);  /* All slave IRQs disabled for now */
}

void pic_send_eoi(u8 irq) {
    /* If the IRQ came from the slave PIC (IRQ 8-15),
     * we need to send EOI to both slave AND master */
    if (irq >= 8)
        outb(PIC2_CMD, PIC_EOI);
    outb(PIC1_CMD, PIC_EOI);
}
