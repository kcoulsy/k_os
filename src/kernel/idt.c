/*
 * idt.c - Interrupt Descriptor Table setup and exception handlers
 *
 * We build a table of 256 entries, wire up handlers for the CPU
 * exceptions we care about, and load it with lidt.
 *
 * When an exception fires:
 *   1. CPU looks up the vector in the IDT
 *   2. Jumps to our assembly stub (isr_stub_N in isr.asm)
 *   3. The stub saves registers and calls isr_handler() here
 *   4. We print what went wrong and halt
 */

#include "idt.h"

/* From kernel.c — we reuse the print functions */
extern void print(const char *str, char color);
extern void print_hex(u32 value, char color);
extern void print_dec(u32 value, char color);

#define VGA_RED     0x4
#define VGA_WHITE   0xF
#define VGA_YELLOW  0xE
#define VGA_LTRED   0xC

/* GDT code segment offset — must match gdt.asm */
#define KERNEL_CS 0x08

/* IDT entry — 8 bytes, packed so the compiler doesn't add padding */
typedef struct {
    u16 offset_low;    /* Handler address bits 0-15 */
    u16 selector;      /* Code segment selector */
    u8  zero;          /* Always 0 */
    u8  type_attr;     /* Type and attributes */
    u16 offset_high;   /* Handler address bits 16-31 */
} __attribute__((packed)) idt_entry_t;

/* IDT descriptor — tells the CPU where the table is */
typedef struct {
    u16 limit;         /* Size of IDT in bytes minus 1 */
    u32 base;          /* Address of first entry */
} __attribute__((packed)) idt_ptr_t;

/* The actual table: 256 entries */
static idt_entry_t idt[256];
static idt_ptr_t   idt_descriptor;

/* Assembly stubs defined in isr.asm */
extern void isr0(void);
extern void isr6(void);
extern void isr8(void);
extern void isr13(void);
extern void isr14(void);

/* Set one IDT entry */
static void idt_set_gate(u8 num, u32 handler, u16 selector, u8 type_attr) {
    idt[num].offset_low  = handler & 0xFFFF;
    idt[num].selector    = selector;
    idt[num].zero        = 0;
    idt[num].type_attr   = type_attr;
    idt[num].offset_high = (handler >> 16) & 0xFFFF;
}

/* Human-readable exception names */
static const char *exception_names[] = {
    "Divide by Zero (#DE)",          /* 0 */
    "Debug (#DB)",                   /* 1 */
    "Non-Maskable Interrupt",        /* 2 */
    "Breakpoint (#BP)",              /* 3 */
    "Overflow (#OF)",                /* 4 */
    "Bound Range Exceeded (#BR)",    /* 5 */
    "Invalid Opcode (#UD)",          /* 6 */
    "Device Not Available (#NM)",    /* 7 */
    "Double Fault (#DF)",            /* 8 */
    "Coprocessor Segment Overrun",   /* 9 */
    "Invalid TSS (#TS)",             /* 10 */
    "Segment Not Present (#NP)",     /* 11 */
    "Stack-Segment Fault (#SS)",     /* 12 */
    "General Protection Fault (#GP)",/* 13 */
    "Page Fault (#PF)",              /* 14 */
};

/*
 * C-level interrupt handler — called from the assembly stubs.
 * Prints the exception info and halts. For a real OS we'd want
 * to recover gracefully, but for now crashing loudly is the right
 * thing — it tells us exactly what went wrong.
 */
void isr_handler(registers_t *regs) {
    print("\n", VGA_WHITE);
    print("=== KERNEL PANIC ===\n", VGA_LTRED);

    print("Exception: ", VGA_WHITE);
    if (regs->int_no < 15) {
        print(exception_names[regs->int_no], VGA_LTRED);
    } else {
        print("Unknown (", VGA_LTRED);
        print_dec(regs->int_no, VGA_LTRED);
        print(")", VGA_LTRED);
    }
    print("\n", VGA_WHITE);

    print("Error code: ", VGA_WHITE);
    print_hex(regs->err_code, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("EIP: ", VGA_WHITE);
    print_hex(regs->eip, VGA_YELLOW);
    print("  CS: ", VGA_WHITE);
    print_hex(regs->cs, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("EAX: ", VGA_WHITE);
    print_hex(regs->eax, VGA_YELLOW);
    print("  EBX: ", VGA_WHITE);
    print_hex(regs->ebx, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("ECX: ", VGA_WHITE);
    print_hex(regs->ecx, VGA_YELLOW);
    print("  EDX: ", VGA_WHITE);
    print_hex(regs->edx, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("ESP: ", VGA_WHITE);
    print_hex(regs->esp, VGA_YELLOW);
    print("  EBP: ", VGA_WHITE);
    print_hex(regs->ebp, VGA_YELLOW);
    print("\n", VGA_WHITE);

    print("EFLAGS: ", VGA_WHITE);
    print_hex(regs->eflags, VGA_YELLOW);
    print("\n", VGA_WHITE);

    /* Extra info for page faults: CR2 holds the faulting address */
    if (regs->int_no == 14) {
        u32 cr2;
        __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
        print("CR2 (fault addr): ", VGA_WHITE);
        print_hex(cr2, VGA_YELLOW);
        print("\n", VGA_WHITE);
    }

    print("\nSystem halted.", VGA_LTRED);

    /* Halt: disable interrupts and stop */
    __asm__ volatile("cli; hlt");
}

void idt_init(void) {
    /* Zero the whole table — any unset entry has present=0,
     * so the CPU will triple-fault if an unhandled interrupt fires.
     * That's fine — it means we'll know about it. */
    for (int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    /* 0x8E = present=1, DPL=00, type=0xE (32-bit interrupt gate)
     * Interrupt gates automatically disable interrupts (clear IF)
     * when the handler is entered. */
    idt_set_gate(0,  (u32)isr0,  KERNEL_CS, 0x8E);  /* Divide by zero */
    idt_set_gate(6,  (u32)isr6,  KERNEL_CS, 0x8E);  /* Invalid opcode */
    idt_set_gate(8,  (u32)isr8,  KERNEL_CS, 0x8E);  /* Double fault */
    idt_set_gate(13, (u32)isr13, KERNEL_CS, 0x8E);  /* GPF */
    idt_set_gate(14, (u32)isr14, KERNEL_CS, 0x8E);  /* Page fault */

    /* Load the IDT */
    idt_descriptor.limit = sizeof(idt) - 1;
    idt_descriptor.base  = (u32)&idt;

    __asm__ volatile("lidt (%0)" : : "r"(&idt_descriptor));
}
