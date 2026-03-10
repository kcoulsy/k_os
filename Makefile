ASM = nasm
CC = tools/i686-elf/bin/i686-elf-gcc
LD = tools/i686-elf/bin/i686-elf-ld
QEMU = qemu-system-i386

CFLAGS = -ffreestanding -Wall -Wextra -std=c11 -Isrc/kernel
LDFLAGS = -T src/kernel/linker.ld --oformat binary

BOOT_BIN = build/boot.bin
KERNEL_BIN = build/kernel.bin
OS_IMAGE = build/k_os.bin

# All kernel C sources
KERNEL_C_SRCS = src/kernel/kernel.c src/kernel/memory.c src/kernel/pmm.c src/kernel/idt.c \
                src/kernel/pic.c src/kernel/timer.c src/kernel/keyboard.c \
                src/kernel/paging.c src/kernel/vmm.c
KERNEL_C_OBJS = $(patsubst src/kernel/%.c,build/%.o,$(KERNEL_C_SRCS))

# Assembly objects (besides kernel_entry)
KERNEL_ASM_OBJS = build/isr.o build/paging_boot.o

all: $(OS_IMAGE)

# Bootloader
$(BOOT_BIN): src/boot/boot.asm src/boot/gdt.asm
	@mkdir -p build
	$(ASM) -f bin $< -o $@

# Kernel C sources
build/%.o: src/kernel/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

# Kernel assembly sources
build/isr.o: src/kernel/isr.asm
	@mkdir -p build
	$(ASM) -f elf32 $< -o $@

build/paging_boot.o: src/kernel/paging_boot.asm
	@mkdir -p build
	$(ASM) -f elf32 $< -o $@

# Kernel entry point
build/kernel_entry.o: src/kernel/kernel_entry.asm
	@mkdir -p build
	$(ASM) -f elf32 $< -o $@

# Link kernel
$(KERNEL_BIN): build/kernel_entry.o $(KERNEL_C_OBJS) $(KERNEL_ASM_OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

# Combine bootloader + kernel.
# Pad to 9KB (512 boot + 8KB kernel = 17 sectors).
# The bootloader reads 16 sectors for the kernel, so the image must
# be at least that big or the BIOS read will fail.
$(OS_IMAGE): $(BOOT_BIN) $(KERNEL_BIN)
	cat $^ > $@
	truncate -s 8704 $@

run: $(OS_IMAGE)
	$(QEMU) -drive format=raw,file=$(OS_IMAGE)

clean:
	rm -rf build

.PHONY: all run clean
