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
                src/kernel/paging.c src/kernel/vmm.c \
                src/kernel/process.c src/kernel/scheduler.c src/kernel/user_tasks.c \
                src/kernel/tss.c src/kernel/syscall.c \
                src/kernel/ata.c src/kernel/block.c src/kernel/partition.c \
                src/kernel/fat32.c src/kernel/vfs.c src/kernel/elf.c
KERNEL_C_OBJS = $(patsubst src/kernel/%.c,build/%.o,$(KERNEL_C_SRCS))

# Assembly objects (besides kernel_entry)
KERNEL_ASM_OBJS = build/isr.o build/paging_boot.o build/context.o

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

build/context.o: src/kernel/context.asm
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
# Pad to 32.5KB (512 boot + 32KB kernel = 65 sectors).
# The bootloader reads 64 sectors for the kernel, so the image must
# be at least that big or the BIOS read will fail.
$(OS_IMAGE): $(BOOT_BIN) $(KERNEL_BIN)
	cat $^ > $@
	truncate -s 33280 $@

run: $(OS_IMAGE)
	$(QEMU) -drive format=raw,file=$(OS_IMAGE),if=floppy,index=0 -drive format=raw,file=images/disk.img,if=ide,index=1 -boot a

clean:
	rm -rf build

.PHONY: all run clean
