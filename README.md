# VoidOS

A small 32-bit x86 kernel that boots from a GRUB ISO and drops into a text-mode
shell. No libc, no OS, no frameworks: multiboot, VGA, serial and PS/2 ports are
driven directly.

## What works

- GRUB multiboot entry, 32-bit protected mode, a 16 KiB stack.
- VGA text console with scrolling and a hardware cursor.
- COM1 serial log at 115200 baud.
- PS/2 keyboard polling with shift, backspace and enter.
- Serial input as a second input source, useful for automation.
- Shell commands: `help`, `echo TEXT`, `clear`, `about`, `halt`.
- A QEMU smoke test that boots the ISO, runs commands and checks the serial log.

## Build

Requires `nasm`, a 32-bit-capable `gcc`, `ld`, `grub-mkrescue`, `xorriso`, and
`qemu-system-i386` for running.

```sh
make          # build/voidos.iso
make run      # boot it with serial on the terminal
make test     # headless QEMU boot + command smoke test
make clean
```

`make run` opens the QEMU display; the shell also writes to the terminal through
`-serial mon:stdio`.

## Using it

```text
VoidOS 0.2
VGA console ready. Keyboard polling ready.

voidos> help
commands: help, echo TEXT, clear, about, halt
voidos> echo hello from the kernel
hello from the kernel
voidos> halt
```

`halt` writes to QEMU's `isa-debug-exit` port when present, so automated tests
exit instead of hanging. On real hardware it halts the CPU.

## How it boots

```text
GRUB -> loader.s (multiboot header, stack) -> kmain()
                                            -> vga_clear, serial_init
                                            -> shell: prompt, read, run
```

- `loader.s` is the multiboot entry point. It sets `esp` to the top of a static
  stack and calls `kmain`.
- `linker.ld` places the kernel at 1 MiB and lays out `.text`, `.rodata`,
  `.data` and `.bss`.
- `kernel.c` owns the console, serial, keyboard and shell.
- Input is polled from serial first, then the PS/2 controller. Polling avoids an
  IDT/PIC setup for this milestone; the shell is the only process.

## Layout

```text
loader.s              multiboot entry and stack
linker.ld             kernel memory layout
kernel.c              console, serial, keyboard, shell
iso/boot/grub/        GRUB config
tests/test.sh         QEMU boot and command smoke test
Makefile              build, run, test, clean
```

## Known limits

- Polled keyboard/serial input; no interrupts, timer, or scheduler.
- No paging, heap, filesystem, userspace, or system calls.
- No IDT/GDT setup of its own; it relies on the flat protected-mode state GRUB
  leaves behind.
- Shell input is one line at a time, with a 128-byte cap.
- Not tested on physical hardware; QEMU is the target.
