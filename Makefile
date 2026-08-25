# PROTON 32-bit System — Multiboot kernel + GNU GRUB loader

CC      := gcc
AS      := gcc
LD      := ld
OBJCOPY := objcopy
PYTHON  := python3

CFLAGS := -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic \
          -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
          -Wall -Wextra -O2 -Iinclude
ASFLAGS := -m32 -ffreestanding
LDFLAGS := -m elf_i386 -T linker.ld -n -nostdlib -z noexecstack

GRUB_CFLAGS := -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic \
               -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
               -Wall -Wextra -Os -fomit-frame-pointer
GRUB_LDFLAGS := -m elf_i386 -T grub/boot.ld -n -nostdlib -z noexecstack

KERNEL_OBJS := \
	build/boot.o \
	build/kernel.o \
	build/vga.o \
	build/string.o \
	build/gdt.o \
	build/idt.o \
	build/isr.o \
	build/pic.o \
	build/pit.o \
	build/keyboard.o \
	build/memory.o \
	build/rtc.o \
	build/cpu.o \
	build/fs.o \
	build/snake.o \
	build/gfx.o \
	build/mouse.o \
	build/gui.o \
	build/shell.o

.PHONY: all kernel iso iso-grub verify clean run web help

all: iso verify

help:
	@echo "PROTON 32-bit System"
	@echo "  make          build kernel + GRUB ISO"
	@echo "  make run      boot ISO in qemu-system-i386"
	@echo "  make iso-grub rebuild ISO with system grub-mkrescue (if installed)"
	@echo "  make web      serve the live VGA emulator"
	@echo "  make clean"

build:
	mkdir -p build

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: src/%.S | build
	$(AS) $(ASFLAGS) -c $< -o $@

build/proton.elf: $(KERNEL_OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(KERNEL_OBJS)
	@echo "kernel ELF  $@"

build/proton.bin: build/proton.elf
	$(OBJCOPY) -O binary $< $@
	@echo "kernel BIN  $@  ($$(wc -c < $@) bytes)"

build/grub_boot.o: grub/boot.S | build
	$(AS) $(ASFLAGS) -c $< -o $@

build/grub_menu.o: grub/menu.c | build
	$(CC) $(GRUB_CFLAGS) -c $< -o $@

build/grub.elf: build/grub_boot.o build/grub_menu.o grub/boot.ld
	$(LD) $(GRUB_LDFLAGS) -o $@ build/grub_boot.o build/grub_menu.o

build/grub.bin: build/grub.elf
	$(OBJCOPY) -O binary -j .text -j .rodata -j .data -j .header $< $@
	@echo "GRUB loader $@  ($$(wc -c < $@) bytes)"

build/proton.iso: build/grub.bin build/proton.bin build/proton.elf iso/boot/grub/grub.cfg tools/mkiso.py
	$(PYTHON) tools/mkiso.py \
		--grub build/grub.bin \
		--kernel-bin build/proton.bin \
		--kernel-elf build/proton.elf \
		--grub-cfg iso/boot/grub/grub.cfg \
		-o $@

kernel: build/proton.elf build/proton.bin

iso: build/proton.iso

iso-grub: build/proton.elf
	mkdir -p build/isodir/boot/grub
	cp build/proton.elf build/isodir/boot/proton.bin
	cp iso/boot/grub/grub.cfg build/isodir/boot/grub/grub.cfg
	grub-mkrescue -o build/proton-grub.iso build/isodir
	@echo "wrote build/proton-grub.iso"

verify: build/proton.iso
	$(PYTHON) tools/verify.py

run: build/proton.iso
	qemu-system-i386 -cdrom build/proton.iso -m 32 -serial stdio

run-kernel: build/proton.elf
	qemu-system-i386 -kernel build/proton.elf -m 32 -serial stdio

web:
	-cp -f build/proton.iso web/proton.iso
	@if [ -x /tmp/venv/bin/python ]; then \
		/tmp/venv/bin/python tools/vga_server.py; \
	else \
		$(PYTHON) tools/vga_server.py; \
	fi

clean:
	rm -rf build
