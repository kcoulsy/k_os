/*
 * idt.h - Interrupt Descriptor Table
 *
 * The IDT tells the CPU what to do when an interrupt fires.
 * Each entry points to a handler function (an ISR — Interrupt Service Routine).
 *
 * x86 has 256 interrupt vectors:
 *   0-31:    CPU exceptions (divide by zero, page fault, etc.)
 *   32-47:   Hardware IRQs (keyboard, timer, etc.) — we'll add these later
 *   48-255:  Software interrupts (syscalls, etc.)
 *
 * For now we handle the important CPU exceptions:
 *   0:  Divide by zero (#DE)
 *   6:  Invalid opcode (#UD)
 *   8:  Double fault (#DF)
 *   13: General protection fault (#GP)
 *   14: Page fault (#PF)
 *
 * Each IDT entry is 8 bytes with this layout:
 *   Bits 0-15:   Handler address low 16 bits
 *   Bits 16-31:  Code segment selector (0x08 for our GDT)
 *   Bits 32-39:  Reserved (zero)
 *   Bits 40-47:  Type/attributes
 *                  - bit 7: Present (1 = valid)
 *                  - bits 5-6: DPL (ring level, 0 = kernel)
 *                  - bit 4: 0 (storage segment)
 *                  - bits 0-3: gate type (0xE = 32-bit interrupt gate)
 *   Bits 48-63:  Handler address high 16 bits
 */

#ifndef IDT_H
#define IDT_H

#include "types.h"

/* CPU pushes these registers onto the stack when an interrupt fires.
 * Our assembly stubs push the rest. This struct matches that stack layout
 * so the C handler can read everything by pointer. */
typedef struct {
    /* Pushed by our assembly stub (pusha) */
    u32 edi, esi, ebp, esp, ebx, edx, ecx, eax;
    /* Pushed by our assembly stub */
    u32 int_no, err_code;
    /* Pushed by the CPU automatically */
    u32 eip, cs, eflags;
} registers_t;

/* Initialize the IDT and load it with lidt. Call once at boot. */
void idt_init(void);

#endif
