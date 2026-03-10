ASM = nasm
QEMU = qemu-system-i386

BOOT_SRC = src/boot.asm
BOOT_BIN = build/boot.bin

all: $(BOOT_BIN)

$(BOOT_BIN): $(BOOT_SRC) src/gdt.asm
	@mkdir -p build
	$(ASM) -f bin $< -o $@

run: $(BOOT_BIN)
	$(QEMU) -drive format=raw,file=$(BOOT_BIN)

clean:
	rm -rf build

.PHONY: all run clean
