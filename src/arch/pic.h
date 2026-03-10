/*
 * pic.h - 8259 Programmable Interrupt Controller
 *
 * The PC has two PICs chained together (master + slave), giving us
 * 16 hardware interrupt lines (IRQ 0-15).
 *
 * Problem: by default, the BIOS maps IRQ 0-7 to interrupt vectors 8-15.
 * But vectors 8-15 are CPU exceptions (double fault, GPF, etc.)!
 * So we remap the PICs:
 *   Master (IRQ 0-7)  -> vectors 32-39
 *   Slave  (IRQ 8-15) -> vectors 40-47
 *
 * After an IRQ fires, we must send an "End of Interrupt" (EOI)
 * signal to the PIC or it won't send any more interrupts.
 */

#ifndef PIC_H
#define PIC_H

#include "types.h"

/* IRQ vector offsets after remapping */
#define PIC1_OFFSET  32
#define PIC2_OFFSET  40

/* Initialize and remap both PICs */
void pic_init(void);

/* Send End-of-Interrupt for a given IRQ number (0-15) */
void pic_send_eoi(u8 irq);

#endif
