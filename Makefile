ASM = nasm
CC = tools/i686-elf/bin/i686-elf-gcc
LD = tools/i686-elf/bin/i686-elf-ld
QEMU = qemu-system-i386

CFLAGS = -ffreestanding -Wall -Wextra -std=c11
LDFLAGS = -T src/linker.ld --oformat binary

BOOT_SRC = src/boot.asm
BOOT_BIN = build/boot.bin
KERNEL_BIN = build/kernel.bin
OS_IMAGE = build/k_os.bin

all: $(OS_IMAGE)

# Assemble the bootloader (512 bytes)
$(BOOT_BIN): $(BOOT_SRC) src/gdt.asm
	@mkdir -p build
	$(ASM) -f bin $< -o $@

# Compile kernel C code to object file
build/kernel.o: src/kernel.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble kernel entry point
build/kernel_entry.o: src/kernel_entry.asm
	@mkdir -p build
	$(ASM) -f elf32 $< -o $@

# Link kernel: entry point first, then C code
$(KERNEL_BIN): build/kernel_entry.o build/kernel.o
	$(LD) $(LDFLAGS) -o $@ $^

# Combine: bootloader + kernel = OS image
# Pad kernel to full sector boundaries so BIOS can read complete sectors
$(OS_IMAGE): $(BOOT_BIN) $(KERNEL_BIN)
	cat $^ > $@
	truncate -s %512 $@

run: $(OS_IMAGE)
	$(QEMU) -drive format=raw,file=$(OS_IMAGE)

clean:
	rm -rf build

.PHONY: all run clean
