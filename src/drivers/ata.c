/*
 * ata.c - ATA/IDE PIO driver
 *
 * Simple PIO mode driver for ATA hard drives.
 * Uses polling (no interrupts) for simplicity.
 */

#include "ata.h"
#include "port.h"

static u16 ata_base = ATA_PRIMARY_BASE;

/* Wait for drive to be ready (not busy) */
static void ata_wait_ready(void) {
    while (inb(ata_base + ATA_STATUS) & ATA_SR_BUSY)
        ;
}

/* Wait for data ready (DRQ bit) */
static void ata_wait_drq(void) {
    u8 status;
    do {
        status = inb(ata_base + ATA_STATUS);
    } while (!(status & ATA_SR_DRQ) && !(status & ATA_SR_ERROR));
}

/* 400ns delay between commands */
static void ata_delay(void) {
    for (int i = 0; i < 4; i++) {
        inb(ata_base + ATA_STATUS);
    }
}

void ata_init(void) {
    /* Select master drive */
    outb(ata_base + ATA_DRIVE_SEL, 0xA0);
    ata_delay();
    
    /* Reset both drives on channel */
    outb(ata_base + ATA_DRIVE_SEL, 0xA0);
    ata_delay();
    
    /* Check if drive exists */
    outb(ata_base + ATA_SECT_COUNT, 0);
    outb(ata_base + ATA_LBA_LOW, 0);
    outb(ata_base + ATA_LBA_MID, 0);
    outb(ata_base + ATA_LBA_HIGH, 0);
    outb(ata_base + ATA_COMMAND, ATA_CMD_IDENTIFY);
    ata_delay();
    
    u8 status = inb(ata_base + ATA_STATUS);
    if (status == 0) {
        /* No drive detected */
        return;
    }
    
    /* Wait until BSY clears */
    while (inb(ata_base + ATA_STATUS) & ATA_SR_BUSY)
        ;

    /* Check for ATAPI or SATA */
    u8 lba_mid = inb(ata_base + ATA_LBA_MID);
    u8 lba_high = inb(ata_base + ATA_LBA_HIGH);

    if (lba_mid != 0 || lba_high != 0) {
        /* Not an ATA drive */
        return;
    }

    /* Wait for DRQ then drain the 256 words of IDENTIFY data so the
     * drive is ready for subsequent read/write commands. */
    ata_wait_drq();
    for (int i = 0; i < 256; i++) {
        inw(ata_base + ATA_DATA);
    }
}

int ata_read_sectors(u32 lba, u8 count, void *buffer) {
    u8 *buf = (u8 *)buffer;
    
    /* LBA28 setup */
    u8 lba_low = lba & 0xFF;
    u8 lba_mid = (lba >> 8) & 0xFF;
    u8 lba_high = (lba >> 16) & 0xFF;
    u8 drive_sel = 0xE0 | ((lba >> 24) & 0x0F);
    
    ata_wait_ready();
    
    outb(ata_base + ATA_DRIVE_SEL, drive_sel);
    ata_delay();
    outb(ata_base + ATA_SECT_COUNT, count);
    outb(ata_base + ATA_LBA_LOW, lba_low);
    outb(ata_base + ATA_LBA_MID, lba_mid);
    outb(ata_base + ATA_LBA_HIGH, lba_high);
    outb(ata_base + ATA_COMMAND, ATA_CMD_READ_PIO);
    
    for (int sec = 0; sec < count; sec++) {
        ata_wait_drq();
        
        if (inb(ata_base + ATA_STATUS) & ATA_SR_ERROR) {
            return -1;
        }
        
        /* Read 256 words (512 bytes) */
        for (int i = 0; i < 256; i++) {
            u16 data = inw(ata_base + ATA_DATA);
            buf[sec * 512 + i * 2] = data & 0xFF;
            buf[sec * 512 + i * 2 + 1] = (data >> 8) & 0xFF;
        }
    }
    
    return 0;
}

int ata_write_sectors(u32 lba, u8 count, void *buffer) {
    u8 *buf = (u8 *)buffer;
    
    /* LBA28 setup */
    u8 lba_low = lba & 0xFF;
    u8 lba_mid = (lba >> 8) & 0xFF;
    u8 lba_high = (lba >> 16) & 0xFF;
    u8 drive_sel = 0xE0 | ((lba >> 24) & 0x0F);
    
    ata_wait_ready();
    
    outb(ata_base + ATA_DRIVE_SEL, drive_sel);
    ata_delay();
    outb(ata_base + ATA_SECT_COUNT, count);
    outb(ata_base + ATA_LBA_LOW, lba_low);
    outb(ata_base + ATA_LBA_MID, lba_mid);
    outb(ata_base + ATA_LBA_HIGH, lba_high);
    outb(ata_base + ATA_COMMAND, ATA_CMD_WRITE_PIO);
    
    for (int sec = 0; sec < count; sec++) {
        ata_wait_drq();
        
        if (inb(ata_base + ATA_STATUS) & ATA_SR_ERROR) {
            return -1;
        }
        
        /* Write 256 words (512 bytes) */
        for (int i = 0; i < 256; i++) {
            u16 data = buf[sec * 512 + i * 2] | (buf[sec * 512 + i * 2 + 1] << 8);
            outw(ata_base + ATA_DATA, data);
        }
    }
    
    /* Flush cache after write */
    outb(ata_base + ATA_COMMAND, 0xE7);
    ata_wait_ready();
    
    return 0;
}

int ata_identify(u16 *buffer) {
    ata_wait_ready();
    
    outb(ata_base + ATA_DRIVE_SEL, 0xA0);
    ata_delay();
    
    outb(ata_base + ATA_COMMAND, ATA_CMD_IDENTIFY);
    ata_wait_ready();
    
    if (inb(ata_base + ATA_STATUS) & ATA_SR_ERROR) {
        return -1;
    }
    
    for (int i = 0; i < 256; i++) {
        buffer[i] = inw(ata_base + ATA_DATA);
    }
    
    return 0;
}
