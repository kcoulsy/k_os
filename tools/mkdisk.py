#!/usr/bin/env python3
"""
mkdisk.py - Create a FAT32 disk image for k_os

Usage: python3 mkdisk.py [image_size_mb] [output_file]
Default: 64MB disk image at build/disk.img
"""

import sys
import struct
import math


def create_fat32_image(size_mb, output_file):
    """Create a FAT32 formatted disk image"""

    # Calculate sizes
    sector_size = 512
    sectors_per_cluster = 1
    reserved_sectors = 32
    num_fats = 2
    root_entries = 0  # FAT32 uses root cluster
    total_sectors = (size_mb * 1024 * 1024) // sector_size

    # FAT32 requires minimum 65525 clusters
    # Calculate sectors per FAT
    fat_size = ((total_sectors - reserved_sectors) // 2 + 2) * 4 // sector_size
    fat_size = max(fat_size, 1)

    # Data start sector
    data_start = reserved_sectors + (num_fats * fat_size)

    # Root cluster (usually cluster 2)
    root_cluster = 2

    # Create image
    image = bytearray(size_mb * 1024 * 1024)

    # MBR (first 512 bytes)
    mbr = bytearray(512)
    # Boot code
    mbr[0:3] = b"\xeb\x58\x90"  # Jump instruction
    mbr[3:11] = b"MSDOS5.0"  # OEM name
    # BPB (offset 11)
    mbr[11:13] = struct.pack("<H", sector_size)  # Bytes per sector
    mbr[13] = sectors_per_cluster  # Sectors per cluster
    mbr[14:16] = struct.pack("<H", reserved_sectors)  # Reserved sectors
    mbr[16] = num_fats  # Number of FATs
    mbr[17:19] = struct.pack("<H", root_entries)  # Root entries (0 for FAT32)
    mbr[19:21] = struct.pack("<H", 0)  # Total sectors (0 for FAT32)
    mbr[21] = 0xF8  # Media descriptor
    mbr[22:24] = struct.pack("<H", 0)  # Sectors per FAT (0 for FAT32)
    mbr[24:26] = struct.pack("<H", 63)  # Sectors per track
    mbr[26:28] = struct.pack("<H", 255)  # Number of heads
    mbr[28:32] = struct.pack("<I", 0)  # Hidden sectors
    mbr[32:36] = struct.pack("<I", total_sectors)  # Total sectors (32-bit)

    # FAT32 EBPB (offset 36)
    mbr[36:40] = struct.pack("<I", fat_size)  # Sectors per FAT
    mbr[40:42] = struct.pack("<H", 0)  # Flags
    mbr[42:44] = struct.pack("<H", 0)  # Version
    mbr[44:48] = struct.pack("<I", root_cluster)  # Root cluster
    mbr[48:50] = struct.pack("<H", 1)  # FSInfo sector
    mbr[50:52] = struct.pack("<H", 6)  # Backup boot sector
    mbr[52:64] = b"\x00" * 12  # Reserved
    mbr[64] = 0x80  # Drive number
    mbr[65] = 0  # Reserved
    mbr[66] = 0x29  # Boot signature
    mbr[67:71] = struct.pack("<I", 0x12345678)  # Volume serial
    mbr[71:82] = b"K_OS       "  # Volume label
    mbr[82:90] = b"FAT32   "  # File system type

    # Boot code (at offset 420)
    mbr[420:422] = b"\x55\xaa"  # Boot signature

    # Partition table entry (offset 446)
    partition_entry = bytearray(16)
    partition_entry[0] = 0x80  # Bootable
    partition_entry[1] = 0x01  # Start head
    partition_entry[2] = 0x01  # Start sector (bits 0-5)
    partition_entry[3] = 0x00  # Start cylinder
    partition_entry[4] = 0x0C  # Partition type (FAT32 LBA)
    partition_entry[5] = 0xFE  # End head
    partition_entry[6] = 0xFF  # End sector
    partition_entry[7] = 0xFF  # End cylinder
    partition_entry[8:12] = struct.pack("<I", 1)  # Start LBA (after MBR)
    partition_entry[12:16] = struct.pack("<I", total_sectors - 1)  # Sector count

    mbr[446:462] = partition_entry
    mbr[510:512] = b"\x55\xaa"  # MBR signature

    image[0:512] = mbr

    # FAT32 boot sector (at sector 1)
    image[512:1024] = mbr

    # FAT table
    fat_offset = reserved_sectors * sector_size
    # First two entries are special
    image[fat_offset : fat_offset + 4] = struct.pack(
        "<I", 0x0FFFFFF8
    )  # Media descriptor
    image[fat_offset + 4 : fat_offset + 8] = struct.pack("<I", 0x0FFFFFFF)  # Reserved
    image[fat_offset + 8 : fat_offset + 12] = struct.pack(
        "<I", 0x0FFFFFFF
    )  # Root directory (end of chain)

    # Copy to second FAT
    image[
        fat_offset + (fat_size * sector_size) : fat_offset
        + (fat_size * sector_size)
        + 12
    ] = image[fat_offset : fat_offset + 12]

    # Write image
    with open(output_file, "wb") as f:
        f.write(image)

    print(f"Created {size_mb}MB FAT32 disk image: {output_file}")
    print(f"Total sectors: {total_sectors}")
    print(f"Sectors per FAT: {fat_size}")
    print(f"Root cluster: {root_cluster}")


if __name__ == "__main__":
    size_mb = int(sys.argv[1]) if len(sys.argv) > 1 else 64
    output_file = sys.argv[2] if len(sys.argv) > 2 else "images/disk.img"
    create_fat32_image(size_mb, output_file)
