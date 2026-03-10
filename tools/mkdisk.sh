#!/bin/bash
#
# mkdisk.sh - Create a FAT32 disk image for k_os
#
# Usage: ./mkdisk.sh [image_size_mb] [output_file]
# Default: 64MB disk image at build/disk.img
#

set -e

# Configuration
DISK_SIZE_MB=${1:-64}
OUTPUT_FILE=${2:-build/disk.img}

# Create build directory if needed
mkdir -p $(dirname $OUTPUT_FILE)

echo "Creating ${DISK_SIZE_MB}MB disk image..."

# Create raw disk image using mtools (no mount needed)
# This creates a FAT32 image directly

# First create empty file
dd if=/dev/zero of=$OUTPUT_FILE bs=1M count=$DISK_SIZE_MB status=progress

# Format as FAT32
mkfs.fat -F 32 -n "K_OS" $OUTPUT_FILE

echo ""
echo "Disk image created: $OUTPUT_FILE"
echo "Size: ${DISK_SIZE_MB}MB"
echo ""
echo "To use with QEMU:"
echo "  make run"
echo ""
echo "To copy files to the image:"
echo "  mcopy -i $OUTPUT_FILE your_file.bin ::/"
