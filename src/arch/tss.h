/*
 * tss.h - Task State Segment
 *
 * The TSS is used by the CPU for privilege level transitions.
 * When switching from Ring 3 to Ring 0 (via interrupt or syscall),
 * the CPU automatically loads ESP0 and SS0 from the TSS.
 *
 * We only use ESP0/SS0 - the kernel stack pointer for Ring 0 entry.
 * Everything else is unused in our simple implementation.
 */

#ifndef TSS_H
#define TSS_H

#include "types.h"

/* TSS structure (104 bytes) */
typedef struct {
    u32 prev_tss;       /* Previous TSS (unused) */
    u32 esp0;           /* Kernel stack pointer (Ring 0) */
    u32 ss0;            /* Kernel stack segment (Ring 0) */
    u32 esp1;           /* Unused (Ring 1) */
    u32 ss1;            /* Unused (Ring 1) */
    u32 esp2;           /* Unused (Ring 2) */
    u32 ss2;            /* Unused (Ring 2) */
    u32 cr3;            /* Page directory (unused - we set CR3 directly) */
    u32 eip;            /* Saved EIP (unused) */
    u32 eflags;         /* Saved EFLAGS (unused) */
    u32 eax;            /* Saved registers (unused) */
    u32 ecx;
    u32 edx;
    u32 ebx;
    u32 esp;
    u32 ebp;
    u32 esi;
    u32 edi;
    u32 es;             /* Saved segments (unused) */
    u32 cs;
    u32 ss;
    u32 ds;
    u32 fs;
    u32 gs;
    u32 ldt;            /* LDT segment (unused) */
    u16 trap;           /* Trap flag (unused) */
    u16 iomap_base;     /* IO map base address (unused) */
} __attribute__((packed)) tss_t;

/* GDT selector for TSS (will be added after user segments) */
#define TSS_SEG 0x28

/* Initialize TSS with kernel stack */
void tss_init(void);

/* Set kernel stack for privilege transitions */
void tss_set_stack(u32 esp0, u16 ss0);

/* Get current TSS structure */
tss_t *tss_get(void);

#endif
