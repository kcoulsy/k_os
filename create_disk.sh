#!/bin/bash
# Convenience script to create FAT32 disk image
# Usage: ./create_disk.sh [size_mb]

PYTHON="/c/msys64/mingw64/bin/python.exe"
SIZE=${1:-64}

# Create images directory if needed
mkdir -p images

echo "Creating ${SIZE}MB disk image in images/..."
$PYTHON tools/mkdisk.py $SIZE images/disk.img
echo "Done! Disk image at: images/disk.img"
