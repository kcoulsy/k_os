/*
 * mouse.c - PS/2 mouse driver
 *
 * The PS/2 mouse is the "auxiliary" device on the keyboard controller.
 * It communicates via ports 0x60 (data) and 0x64 (command/status).
 * Mouse data arrives on IRQ12 (slave PIC IRQ4).
 *
 * Each mouse movement generates a 3-byte packet:
 *   Byte 0: buttons + sign/overflow bits
 *   Byte 1: X movement (signed)
 *   Byte 2: Y movement (signed)
 */

#include "mouse.h"
#include "port.h"
#include "framebuffer.h"

#define PS2_DATA    0x60
#define PS2_CMD     0x64

static int mouse_x = 0;
static int mouse_y = 0;
static u8 mouse_buttons = 0;

/* 3-byte packet state machine */
static u8 mouse_cycle = 0;
static u8 mouse_packet[3];

/* Wait for the PS/2 controller to be ready to accept data */
static void mouse_wait_write(void) {
    for (int i = 0; i < 100000; i++) {
        if (!(inb(PS2_CMD) & 0x02)) return;
    }
}

/* Wait for data to be available from the PS/2 controller */
static void mouse_wait_read(void) {
    for (int i = 0; i < 100000; i++) {
        if (inb(PS2_CMD) & 0x01) return;
    }
}

/* Send a command to the mouse (auxiliary device) */
static void mouse_write(u8 data) {
    mouse_wait_write();
    outb(PS2_CMD, 0xD4);    /* Tell controller: next byte goes to mouse */
    mouse_wait_write();
    outb(PS2_DATA, data);
}

/* Read a byte from the mouse */
static u8 mouse_read(void) {
    mouse_wait_read();
    return inb(PS2_DATA);
}

void mouse_init(void) {
    /* Enable the auxiliary (mouse) device */
    mouse_wait_write();
    outb(PS2_CMD, 0xA8);    /* Enable auxiliary device */

    /* Enable IRQ12 */
    mouse_wait_write();
    outb(PS2_CMD, 0x20);    /* Read controller config byte */
    mouse_wait_read();
    u8 status = inb(PS2_DATA);
    status |= 0x02;         /* Set bit 1: enable IRQ12 */
    mouse_wait_write();
    outb(PS2_CMD, 0x60);    /* Write controller config byte */
    mouse_wait_write();
    outb(PS2_DATA, status);

    /* Set defaults */
    mouse_write(0xF6);
    mouse_read();            /* ACK */

    /* Set sample rate to 200 samples/sec for smoother movement */
    mouse_write(0xF3);      /* Set sample rate command */
    mouse_read();            /* ACK */
    mouse_write(200);        /* 200 samples/sec */
    mouse_read();            /* ACK */

    /* Enable data reporting */
    mouse_write(0xF4);
    mouse_read();            /* ACK */

    /* Center the cursor on screen */
    mouse_x = FB_WIDTH / 2;
    mouse_y = FB_HEIGHT / 2;
}

void mouse_irq(void) {
    u8 data = inb(PS2_DATA);

    switch (mouse_cycle) {
    case 0:
        /* First byte: must have bit 3 set (always-1 bit) */
        if (data & 0x08) {
            mouse_packet[0] = data;
            mouse_cycle = 1;
        }
        break;
    case 1:
        mouse_packet[1] = data;
        mouse_cycle = 2;
        break;
    case 2:
        mouse_packet[2] = data;
        mouse_cycle = 0;

        /* Parse the complete packet */
        mouse_buttons = mouse_packet[0] & 0x07;

        /* X movement (signed) */
        s32 dx = (s32)mouse_packet[1];
        if (mouse_packet[0] & 0x10) dx |= 0xFFFFFF00;  /* sign extend */

        /* Y movement (signed, inverted - PS/2 Y is bottom-up) */
        s32 dy = (s32)mouse_packet[2];
        if (mouse_packet[0] & 0x20) dy |= 0xFFFFFF00;

        /* Discard if overflow */
        if (mouse_packet[0] & 0xC0) break;

        /* Apply gentle acceleration for fast movements */
        s32 abs_dx = dx < 0 ? -dx : dx;
        s32 abs_dy = dy < 0 ? -dy : dy;

        if (abs_dx > 10) dx = dx * 2;
        if (abs_dy > 10) dy = dy * 2;

        mouse_x += dx;
        mouse_y -= dy;  /* Invert Y */

        /* Clamp to screen bounds */
        if (mouse_x < 0) mouse_x = 0;
        if (mouse_x >= FB_WIDTH) mouse_x = FB_WIDTH - 1;
        if (mouse_y < 0) mouse_y = 0;
        if (mouse_y >= FB_HEIGHT) mouse_y = FB_HEIGHT - 1;
        break;
    }
}

int mouse_get_x(void) { return mouse_x; }
int mouse_get_y(void) { return mouse_y; }
u8 mouse_get_buttons(void) { return mouse_buttons; }
