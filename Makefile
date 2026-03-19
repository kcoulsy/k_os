ASM = nasm
CC = tools/i686-elf/bin/i686-elf-gcc
LD = tools/i686-elf/bin/i686-elf-ld
QEMU = qemu-system-i386

CFLAGS = -ffreestanding -O2 -Wall -Wextra -std=c11 \
         -Isrc/include -Isrc/kernel -Isrc/mm -Isrc/arch \
         -Isrc/drivers -Isrc/fs -Isrc/proc -Isrc/display \
         -Isrc/shell -Isrc/lib -Isrc/gui -Isrc/apps
LDFLAGS = -T linker.ld --oformat binary

BOOT_BIN = build/boot.bin
KERNEL_BIN = build/kernel.bin
OS_IMAGE = build/k_os.bin

# Kernel C sources by subsystem
KERNEL_C_SRCS = src/kernel/main.c

MM_C_SRCS = src/mm/pmm.c src/mm/memory.c src/mm/paging.c src/mm/vmm.c

ARCH_C_SRCS = src/arch/idt.c src/arch/pic.c src/arch/tss.c src/arch/syscall.c

DRIVER_C_SRCS = src/drivers/timer.c src/drivers/keyboard.c src/drivers/ata.c src/drivers/mouse.c

FS_C_SRCS = src/fs/vfs.c src/fs/fat32.c src/fs/block.c src/fs/partition.c

PROC_C_SRCS = src/proc/process.c src/proc/scheduler.c src/proc/tasks.c \
              src/proc/user_tasks.c src/proc/elf.c

DISPLAY_C_SRCS = src/display/vga_text.c src/display/console.c \
                 src/display/framebuffer.c src/display/font.c src/display/image.c

SHELL_C_SRCS = src/shell/shell.c

GUI_C_SRCS = src/gui/event.c src/gui/window.c src/gui/desktop.c src/gui/terminal.c \
             src/gui/compositor.c src/gui/winsrv.c src/gui/desktop_shell.c src/gui/wallpaper.c

LIB_C_SRCS = src/lib/string.c

APPS_C_SRCS = src/apps/calculator.c src/apps/editor.c

ALL_C_SRCS = $(KERNEL_C_SRCS) $(MM_C_SRCS) $(ARCH_C_SRCS) $(DRIVER_C_SRCS) \
             $(FS_C_SRCS) $(PROC_C_SRCS) $(DISPLAY_C_SRCS) $(SHELL_C_SRCS) \
             $(GUI_C_SRCS) $(LIB_C_SRCS) $(APPS_C_SRCS)

# Generate object file paths: src/X/Y.c -> build/X/Y.o
ALL_C_OBJS = $(patsubst src/%.c,build/%.o,$(ALL_C_SRCS))

# Assembly objects
KERNEL_ASM_OBJS = build/arch/isr.o build/kernel/paging_boot.o build/arch/context.o

all: $(OS_IMAGE)

# Bootloader
$(BOOT_BIN): src/boot/boot.asm src/boot/gdt.asm
	@mkdir -p build
	$(ASM) -f bin $< -o $@

# Generic rule: compile any C source under src/ into build/
build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Assembly sources
build/arch/isr.o: src/arch/isr.asm
	@mkdir -p build/arch
	$(ASM) -f elf32 $< -o $@

build/kernel/paging_boot.o: src/kernel/paging_boot.asm
	@mkdir -p build/kernel
	$(ASM) -f elf32 $< -o $@

build/arch/context.o: src/arch/context.asm
	@mkdir -p build/arch
	$(ASM) -f elf32 $< -o $@

# Kernel entry point
build/kernel/kernel_entry.o: src/kernel/kernel_entry.asm
	@mkdir -p build/kernel
	$(ASM) -f elf32 $< -o $@

# Link kernel
$(KERNEL_BIN): build/kernel/kernel_entry.o $(ALL_C_OBJS) $(KERNEL_ASM_OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

# Combine bootloader + kernel.
# Pad to 256.5KB (512 boot + 256KB kernel = 513 sectors).
# The bootloader reads 512 sectors for the kernel, so the image must
# be at least that big or the BIOS read will fail.
$(OS_IMAGE): $(BOOT_BIN) $(KERNEL_BIN)
	cat $^ > $@
	truncate -s 262656 $@

run: $(OS_IMAGE)
	$(QEMU) -drive format=raw,file=$(OS_IMAGE),if=floppy,index=0 -drive format=raw,file=images/disk.img,if=ide,index=0 -boot a -machine usb=off -vga std

clean:
	rm -rf build

.PHONY: all run clean
