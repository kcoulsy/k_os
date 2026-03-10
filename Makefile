ASM = nasm
CC = tools/i686-elf/bin/i686-elf-gcc
LD = tools/i686-elf/bin/i686-elf-ld
QEMU = qemu-system-i386

CFLAGS = -ffreestanding -Wall -Wextra -std=c11
LDFLAGS = -T src/kernel/linker.ld --oformat binary

BOOT_BIN = build/boot.bin
KERNEL_BIN = build/kernel.bin
OS_IMAGE = build/k_os.bin

all: $(OS_IMAGE)

# Bootloader
$(BOOT_BIN): src/boot/boot.asm src/boot/gdt.asm
	@mkdir -p build
	$(ASM) -f bin $< -o $@

# Kernel C code
build/kernel.o: src/kernel/kernel.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

# Kernel entry point
build/kernel_entry.o: src/kernel/kernel_entry.asm
	@mkdir -p build
	$(ASM) -f elf32 $< -o $@

# Link kernel
$(KERNEL_BIN): build/kernel_entry.o build/kernel.o
	$(LD) $(LDFLAGS) -o $@ $^

# Combine bootloader + kernel, pad to sector boundary
$(OS_IMAGE): $(BOOT_BIN) $(KERNEL_BIN)
	cat $^ > $@
	truncate -s %512 $@

run: $(OS_IMAGE)
	$(QEMU) -drive format=raw,file=$(OS_IMAGE)

clean:
	rm -rf build

.PHONY: all run clean
