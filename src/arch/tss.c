/*
 * tss.c - Task State Segment implementation
 *
 * The TSS tells the CPU where the kernel stack is when entering
 * Ring 0 from Ring 3. This is essential for handling interrupts
 * and system calls from user mode.
 */

#include "tss.h"
#include "process.h"

/* Static TSS instance - must be in BSS (zeroed) */
static tss_t tss;

/* External reference to GDT (defined in assembly) */
extern u32 gdt_tss;

/* External print function */
extern void print(const char *str, char color);

#define VGA_WHITE   0xF
#define VGA_GREEN   0xA

/* Assembly function to flush TSS (load TR register) */
extern void tss_flush(void);

void tss_init(void) {
    u32 tss_base;
    u32 *gdt_entry;
    
    /* Clear TSS structure */
    for (int i = 0; i < sizeof(tss_t); i++) {
        ((u8 *)&tss)[i] = 0;
    }
    
    /* Initialize ESP0 with a temporary kernel stack */
    /* Will be updated per-process when entering user mode */
    tss.esp0 = 0x80000;  /* Default kernel stack */
    tss.ss0 = 0x10;      /* Kernel data segment */
    
    /* IO map base = size of TSS (no IO map) */
    tss.iomap_base = sizeof(tss_t);
    
    /* Get base address of TSS */
    tss_base = (u32)&tss;
    
    /* Update TSS descriptor in GDT */
    /* The TSS descriptor is at offset 0x28 (5th entry, 8 bytes each) */
    /* GDT starts at 0x800 (loaded by bootloader), entries at offsets:
     * 0x00: Null
     * 0x08: Kernel code
     * 0x10: Kernel data
     * 0x18: User code
     * 0x20: User data
     * 0x28: TSS (descriptor we need to fill)
     */
    gdt_entry = (u32 *)0x800 + (0x28 / 4);
    
    /* Fill TSS descriptor (low 4 bytes) */
    gdt_entry[0] = (0x67 & 0xFFFF) |               /* Limit: 103 (sizeof TSS - 1) */
                   ((tss_base & 0xFFFF) << 16);     /* Base 0-15 */
    
    /* Fill TSS descriptor (high 4 bytes) */
    gdt_entry[1] = ((tss_base >> 16) & 0xFF) |      /* Base 16-23 */
                   (0x89 << 8) |                    /* Access: Present, DPL=0, Type=TSS */
                   (0x40 << 16) |                   /* Flags: 32-bit */
                   ((tss_base >> 24) << 24);        /* Base 24-31 */
    
    /* Load TSS selector into TR register */
    tss_flush();
    
    print("TSS: initialized at 0x", VGA_WHITE);
    extern void print_hex(u32 value, char color);
    print_hex(tss_base, 0xE);
    print(" ESP0=0x", VGA_WHITE);
    print_hex(tss.esp0, 0xE);
    print("\n", VGA_WHITE);
}

void tss_set_stack(u32 esp0, u16 ss0) {
    tss.esp0 = esp0;
    tss.ss0 = ss0;
}

tss_t *tss_get(void) {
    return &tss;
}

/* Get physical address of TSS (for GDT entry) */
u32 tss_get_phys(void) {
    return (u32)&tss;
}
