/*
 * ata.h - ATA/IDE PIO driver interface
 *
 * Provides low-level disk access via ATA PIO mode.
 * Primary channel: ports 0x1F0-0x1F7
 * Supports LBA28 addressing (128GB max)
 */

#ifndef ATA_H
#define ATA_H

#include "types.h"

#define ATA_PRIMARY_BASE    0x1F0
#define ATA_SECONDARY_BASE  0x170

#define ATA_DATA        0x00
#define ATA_ERROR       0x01
#define ATA_SECT_COUNT  0x02
#define ATA_LBA_LOW     0x03
#define ATA_LBA_MID     0x04
#define ATA_LBA_HIGH    0x05
#define ATA_DRIVE_SEL   0x06
#define ATA_STATUS      0x07
#define ATA_COMMAND     0x07

#define ATA_CMD_READ_PIO    0x20
#define ATA_CMD_WRITE_PIO   0x30
#define ATA_CMD_IDENTIFY    0xEC

#define ATA_SR_BUSY     0x80
#define ATA_SR_READY    0x40
#define ATA_SR_DRQ      0x08
#define ATA_SR_ERROR    0x01

void ata_init(void);
int ata_read_sectors(u32 lba, u8 count, void *buffer);
int ata_write_sectors(u32 lba, u8 count, void *buffer);
int ata_identify(u16 *buffer);

#endif
