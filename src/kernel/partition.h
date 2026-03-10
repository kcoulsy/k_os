/*
 * partition.h - MBR partition table parser
 *
 * Parses MBR to find FAT32 partitions.
 * Supports only primary partitions.
 */

#ifndef PARTITION_H
#define PARTITION_H

#include "types.h"

#define PARTITION_TYPE_FAT32_LBA    0x0C
#define PARTITION_TYPE_FAT32        0x0B

/* MBR partition entry */
typedef struct {
    u8 bootable;
    u8 start_head;
    u16 start_sector_cylinder;
    u8 type;
    u8 end_head;
    u16 end_sector_cylinder;
    u32 start_lba;
    u32 sector_count;
} partition_entry_t;

/* Scan MBR and find first FAT32 partition
 * Returns 0 on success, -1 if no FAT32 found
 * Sets *start_lba to partition start sector */
int partition_find_fat32(u32 *start_lba, u32 *sector_count);

#endif
