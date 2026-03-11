/*
 * idt.c - Interrupt Descriptor Table setup and interrupt dispatch
 *
 * Handles two kinds of interrupts:
 *   1. CPU exceptions (vectors 0-31)  -> isr_handler() -> kernel panic
 *   2. Hardware IRQs  (vectors 32-47) -> irq_handler() -> device drivers
 */

#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"
#include "mouse.h"
#include "paging.h"
#include "display.h"

#define VGA_WHITE   0xF
#define VGA_YELLOW  0xE
#define VGA_LTRED   0xC

#define KERNEL_CS 0x08

/* IDT entry — 8 bytes, packed */
typedef struct {
    u16 offset_low;
    u16 selector;
    u8  zero;
    u8  type_attr;
    u16 offset_high;
} __attribute__((packed)) idt_entry_t;

/* IDT descriptor */
typedef struct {
    u16 limit;
    u32 base;
} __attribute__((packed)) idt_ptr_t;

static idt_entry_t idt[256];
static idt_ptr_t   idt_descriptor;

/* Exception stubs from isr.asm */
extern void isr0(void);
extern void isr6(void);
extern void isr8(void);
extern void isr13(void);
extern void isr14(void);

/* Syscall stub from isr.asm */
extern void syscall128(void);

/* IRQ stubs from isr.asm */
extern void irq0(void);
extern void irq1(void);
extern void irq2(void);
extern void irq3(void);
extern void irq4(void);
extern void irq5(void);
extern void irq6(void);
extern void irq7(void);
extern void irq8(void);
extern void irq9(void);
extern void irq10(void);
extern void irq11(void);
extern void irq12(void);
extern void irq13(void);
extern void irq14(void);
extern void irq15(void);

static void idt_set_gate(u8 num, u32 handler, u16 selector, u8 type_attr) {
    idt[num].offset_low  = handler & 0xFFFF;
    idt[num].selector    = selector;
    idt[num].zero        = 0;
    idt[num].type_attr   = type_attr;
    idt[num].offset_high = (handler >> 16) & 0xFFFF;
}

/* Exception names for panic screen */
static const char *exception_names[] = {
    "Divide by Zero (#DE)",
    "Debug (#DB)",
    "Non-Maskable Interrupt",
    "Breakpoint (#BP)",
    "Overflow (#OF)",
    "Bound Range Exceeded (#BR)",
    "Invalid Opcode (#UD)",
    "Device Not Available (#NM)",
    "Double Fault (#DF)",
    "Coprocessor Segment Overrun",
    "Invalid TSS (#TS)",
    "Segment Not Present (#NP)",
    "Stack-Segment Fault (#SS)",
    "General Protection Fault (#GP)",
    "Page Fault (#PF)",
};

/* CPU exception handler — kernel panic */
void isr_handler(registers_t *regs) {
    console_print("\n", VGA_WHITE);
    console_print("=== KERNEL PANIC ===\n", VGA_LTRED);

    console_print("Exception: ", VGA_WHITE);
    if (regs->int_no < 15) {
        console_print(exception_names[regs->int_no], VGA_LTRED);
    } else {
        console_print("Unknown (", VGA_LTRED);
        console_print_dec(regs->int_no, VGA_LTRED);
        console_print(")", VGA_LTRED);
    }
    console_print("\n", VGA_WHITE);

    console_print("Error code: ", VGA_WHITE);
    console_print_hex(regs->err_code, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    console_print("EIP: ", VGA_WHITE);
    console_print_hex(regs->eip, VGA_YELLOW);
    console_print("  CS: ", VGA_WHITE);
    console_print_hex(regs->cs, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    console_print("EAX: ", VGA_WHITE);
    console_print_hex(regs->eax, VGA_YELLOW);
    console_print("  EBX: ", VGA_WHITE);
    console_print_hex(regs->ebx, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    console_print("ECX: ", VGA_WHITE);
    console_print_hex(regs->ecx, VGA_YELLOW);
    console_print("  EDX: ", VGA_WHITE);
    console_print_hex(regs->edx, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    console_print("ESP: ", VGA_WHITE);
    console_print_hex(regs->esp, VGA_YELLOW);
    console_print("  EBP: ", VGA_WHITE);
    console_print_hex(regs->ebp, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    console_print("EFLAGS: ", VGA_WHITE);
    console_print_hex(regs->eflags, VGA_YELLOW);
    console_print("\n", VGA_WHITE);

    if (regs->int_no == 14) {
        u32 cr2;
        __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
        console_print("CR2 (fault addr): ", VGA_WHITE);
        console_print_hex(cr2, VGA_YELLOW);
        console_print("\n", VGA_WHITE);
    }

    console_print("\nSystem halted.", VGA_LTRED);
    __asm__ volatile("cli; hlt");
}

/*
 * Hardware IRQ handler — dispatch to the right driver.
 * Called from irq_common in isr.asm.
 * regs->int_no = IRQ number (0-15), NOT the vector (32-47).
 */
void irq_handler(registers_t *regs) {
    switch (regs->int_no) {
    case 0:
        timer_tick();
        break;
    case 1:
        keyboard_irq();
        break;
    case 12:
        mouse_irq();
        break;
    default:
        /* Unhandled IRQ — just acknowledge and move on */
        break;
    }

    /* Tell the PIC we're done handling this IRQ */
    pic_send_eoi(regs->int_no);
}

void idt_init(void) {
    /* Zero the table */
    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    /* CPU exceptions (0x8E = present, ring 0, 32-bit interrupt gate) */
    idt_set_gate(0,  (u32)isr0,  KERNEL_CS, 0x8E);
    idt_set_gate(6,  (u32)isr6,  KERNEL_CS, 0x8E);
    idt_set_gate(8,  (u32)isr8,  KERNEL_CS, 0x8E);
    idt_set_gate(13, (u32)isr13, KERNEL_CS, 0x8E);
    idt_set_gate(14, (u32)isr14, KERNEL_CS, 0x8E);

    /* Hardware IRQs (vectors 32-47) */
    idt_set_gate(32, (u32)irq0,  KERNEL_CS, 0x8E);
    idt_set_gate(33, (u32)irq1,  KERNEL_CS, 0x8E);
    idt_set_gate(34, (u32)irq2,  KERNEL_CS, 0x8E);
    idt_set_gate(35, (u32)irq3,  KERNEL_CS, 0x8E);
    idt_set_gate(36, (u32)irq4,  KERNEL_CS, 0x8E);
    idt_set_gate(37, (u32)irq5,  KERNEL_CS, 0x8E);
    idt_set_gate(38, (u32)irq6,  KERNEL_CS, 0x8E);
    idt_set_gate(39, (u32)irq7,  KERNEL_CS, 0x8E);
    idt_set_gate(40, (u32)irq8,  KERNEL_CS, 0x8E);
    idt_set_gate(41, (u32)irq9,  KERNEL_CS, 0x8E);
    idt_set_gate(42, (u32)irq10, KERNEL_CS, 0x8E);
    idt_set_gate(43, (u32)irq11, KERNEL_CS, 0x8E);
    idt_set_gate(44, (u32)irq12, KERNEL_CS, 0x8E);
    idt_set_gate(45, (u32)irq13, KERNEL_CS, 0x8E);
    idt_set_gate(46, (u32)irq14, KERNEL_CS, 0x8E);
    idt_set_gate(47, (u32)irq15, KERNEL_CS, 0x8E);

    /* System call vector 0x80 (0xEF = present, DPL=3, interrupt gate) */
    idt_set_gate(0x80, (u32)syscall128, KERNEL_CS, 0xEF);

    /* Load the IDT */
    idt_descriptor.limit = sizeof(idt) - 1;
    idt_descriptor.base  = (u32)&idt;
    __asm__ volatile("lidt (%0)" : : "r"(&idt_descriptor));
}
