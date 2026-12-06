CC ?= gcc
NASM ?= nasm
LD ?= ld
GRUB_MKRESCUE ?= grub-mkrescue
QEMU ?= qemu-system-i386

BUILD := build
CFLAGS := -m32 -std=gnu11 -ffreestanding -fno-pie -fno-stack-protector \
	-fno-builtin -Wall -Wextra -Werror -O2
ASFLAGS := -f elf32
LDFLAGS := -m elf_i386 -T linker.ld
OBJS := $(BUILD)/loader.o $(BUILD)/kernel.o
ISO := $(BUILD)/voidos.iso

.PHONY: all run test clean

all: $(ISO)

$(BUILD)/loader.o: loader.s | $(BUILD)
	$(NASM) $(ASFLAGS) -o $@ $<

$(BUILD)/kernel.o: kernel.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/kernel.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(ISO): $(BUILD)/kernel.elf iso/boot/grub/grub.cfg
	mkdir -p $(BUILD)/iso/boot/grub
	cp $(BUILD)/kernel.elf $(BUILD)/iso/boot/kernel.elf
	cp iso/boot/grub/grub.cfg $(BUILD)/iso/boot/grub/grub.cfg
	$(GRUB_MKRESCUE) -o $@ $(BUILD)/iso

$(BUILD):
	mkdir -p $(BUILD)

run: $(ISO)
	$(QEMU) -cdrom $(ISO) -m 32M -serial mon:stdio

test: $(ISO) tests/test.sh
	tests/test.sh $(ISO)

clean:
	rm -rf $(BUILD)
