# k_os

A hobby operating system built from scratch.

AI has written most of the code in this repo, but it is built step by step from the ground up - no forking existing systems etc.

## Prerequisites

- [NASM](https://www.nasm.us/) — assembler
- [QEMU](https://www.qemu.org/) — emulator

On MSYS2:
```
pacman -S nasm mingw-w64-x86_64-qemu
```

## Build & Run

```
python tools/mkdisk.py 64 # make a disk
make        # assemble the bootloader
make run    # boot it in QEMU
make clean  # remove build artifacts
```
