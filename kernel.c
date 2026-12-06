/* VoidOS: a small 32-bit kernel that boots through GRUB and runs a VGA shell. */

#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((volatile uint16_t *)0xB8000)
#define VGA_ATTR 0x0F
#define SERIAL_PORT 0x3F8
#define DEBUG_EXIT_PORT 0xF4

static size_t cursor_row;
static size_t cursor_col;
static uint8_t vga_attr = VGA_ATTR;
static int shift_down;
static int extended_key;

static inline void outb(uint16_t port, uint8_t value) {
  __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
  uint8_t value;
  __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
  return value;
}

static void halt_forever(void) {
  for (;;)
    __asm__ volatile("cli; hlt");
}

/* ── serial console ─────────────────────────────────────── */

static void serial_init(void) {
  outb(SERIAL_PORT + 1, 0x00); /* disable interrupts */
  outb(SERIAL_PORT + 3, 0x80); /* enable DLAB */
  outb(SERIAL_PORT + 0, 0x01); /* divisor low: 115200 baud */
  outb(SERIAL_PORT + 1, 0x00);
  outb(SERIAL_PORT + 3, 0x03); /* 8 bits, no parity, one stop bit */
  outb(SERIAL_PORT + 2, 0xC7); /* FIFO, clear, 14-byte threshold */
  outb(SERIAL_PORT + 4, 0x0B); /* IRQs disabled, RTS/DSR set */
}

static int serial_ready(void) { return inb(SERIAL_PORT + 5) & 0x20; }

static void serial_putc(char c) {
  while (!serial_ready())
    ;
  outb(SERIAL_PORT, (uint8_t)c);
}

static void serial_write(const char *text) {
  for (size_t i = 0; text[i]; i++) {
    if (text[i] == '\n')
      serial_putc('\r');
    serial_putc(text[i]);
  }
}

static int serial_has_data(void) { return inb(SERIAL_PORT + 5) & 0x01; }

static char serial_read(void) { return (char)inb(SERIAL_PORT); }

/* ── VGA text console ───────────────────────────────────── */

static void vga_move_cursor(void) {
  uint16_t pos = (uint16_t)(cursor_row * VGA_WIDTH + cursor_col);
  outb(0x3D4, 0x0F);
  outb(0x3D5, (uint8_t)(pos & 0xFF));
  outb(0x3D4, 0x0E);
  outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

static void vga_clear(void) {
  for (size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
    VGA_MEMORY[i] = (uint16_t)(' ' | (vga_attr << 8));
  cursor_row = 0;
  cursor_col = 0;
  vga_move_cursor();
}

static void vga_scroll(void) {
  for (size_t row = 1; row < VGA_HEIGHT; row++) {
    for (size_t col = 0; col < VGA_WIDTH; col++)
      VGA_MEMORY[(row - 1) * VGA_WIDTH + col] =
          VGA_MEMORY[row * VGA_WIDTH + col];
  }
  for (size_t col = 0; col < VGA_WIDTH; col++)
    VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + col] =
        (uint16_t)(' ' | (vga_attr << 8));
  cursor_row = VGA_HEIGHT - 1;
}

static void vga_newline(void) {
  cursor_col = 0;
  if (++cursor_row >= VGA_HEIGHT)
    vga_scroll();
}

static void vga_putc(char c) {
  if (c == '\n') {
    vga_newline();
  } else if (c == '\r') {
    cursor_col = 0;
  } else if (c == '\b') {
    if (cursor_col > 0)
      cursor_col--;
  } else {
    VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_col] =
        (uint16_t)((uint8_t)c | (vga_attr << 8));
    if (++cursor_col >= VGA_WIDTH)
      vga_newline();
  }
  vga_move_cursor();
}

static void vga_write(const char *text) {
  for (size_t i = 0; text[i]; i++)
    vga_putc(text[i]);
}

/* ── PS/2 keyboard polling ──────────────────────────────── */

static const char keymap[128] = {
    [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4', [0x06] = '5',
    [0x07] = '6', [0x08] = '7', [0x09] = '8', [0x0A] = '9', [0x0B] = '0',
    [0x0C] = '-', [0x0D] = '=', [0x10] = 'q', [0x11] = 'w', [0x12] = 'e',
    [0x13] = 'r', [0x14] = 't', [0x15] = 'y', [0x16] = 'u', [0x17] = 'i',
    [0x18] = 'o', [0x19] = 'p', [0x1A] = '[', [0x1B] = ']', [0x1E] = 'a',
    [0x1F] = 's', [0x20] = 'd', [0x21] = 'f', [0x22] = 'g', [0x23] = 'h',
    [0x24] = 'j', [0x25] = 'k', [0x26] = 'l', [0x27] = ';', [0x28] = '\'',
    [0x29] = '`', [0x2B] = '\\', [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c',
    [0x2F] = 'v', [0x30] = 'b', [0x31] = 'n', [0x32] = 'm', [0x33] = ',',
    [0x34] = '.', [0x35] = '/', [0x39] = ' ',
};

static const char shiftmap[128] = {
    [0x02] = '!', [0x03] = '@', [0x04] = '#', [0x05] = '$', [0x06] = '%',
    [0x07] = '^', [0x08] = '&', [0x09] = '*', [0x0A] = '(', [0x0B] = ')',
    [0x0C] = '_', [0x0D] = '+', [0x1A] = '{', [0x1B] = '}', [0x27] = ':',
    [0x28] = '"', [0x29] = '~', [0x2B] = '|', [0x33] = '<', [0x34] = '>',
    [0x35] = '?',
};

static int keyboard_has_data(void) { return inb(0x64) & 0x01; }

static int keyboard_getchar(void) {
  if (!keyboard_has_data())
    return -1;
  uint8_t scancode = inb(0x60);
  if (scancode == 0xE0) {
    extended_key = 1;
    return -1;
  }
  if (extended_key) {
    extended_key = 0;
    return -1;
  }
  if (scancode == 0x2A || scancode == 0x36) {
    shift_down = 1;
    return -1;
  }
  if (scancode == 0xAA || scancode == 0xB6) {
    shift_down = 0;
    return -1;
  }
  if (scancode & 0x80)
    return -1;
  if (scancode == 0x1C)
    return '\n';
  if (scancode == 0x0E)
    return '\b';
  if (scancode == 0x01)
    return 0x1B;
  char c = shift_down ? shiftmap[scancode] : keymap[scancode];
  return c ? (unsigned char)c : -1;
}

/* ── input and shell ────────────────────────────────────── */

static int input_getchar(void) {
  if (serial_has_data())
    return (unsigned char)serial_read();
  return keyboard_getchar();
}

static void input_echo(char c) {
  if (c == '\n') {
    vga_putc('\n');
    serial_write("\n");
  } else if (c == '\b') {
    vga_putc('\b');
    vga_putc(' ');
    vga_putc('\b');
    serial_write("\b \b");
  } else {
    vga_putc(c);
    serial_putc(c);
  }
}

static int read_line(char *buffer, size_t size) {
  size_t length = 0;
  for (;;) {
    int c = input_getchar();
    if (c < 0)
      continue;
    if (c == '\n') {
      input_echo('\n');
      buffer[length] = '\0';
      return (int)length;
    }
    if (c == '\b') {
      if (length > 0) {
        length--;
        input_echo('\b');
      }
      continue;
    }
    if (c >= 32 && c < 127 && length + 1 < size) {
      buffer[length++] = (char)c;
      input_echo((char)c);
    }
  }
}

static int starts_with(const char *text, const char *prefix) {
  while (*prefix) {
    if (*text++ != *prefix++)
      return 0;
  }
  return 1;
}

static void command_help(void) {
  vga_write("commands: help, echo TEXT, clear, about, halt\n");
  serial_write("commands: help, echo TEXT, clear, about, halt\n");
}

static void command_about(void) {
  vga_write("VoidOS 0.2 - a 32-bit kernel built from scratch\n");
  vga_write("GRUB boot, VGA text console, PS/2 keyboard, COM1 serial\n");
  serial_write("VoidOS 0.2 - a 32-bit kernel built from scratch\n");
  serial_write("GRUB boot, VGA text console, PS/2 keyboard, COM1 serial\n");
}

static void run_command(const char *line) {
  while (*line == ' ')
    line++;
  if (*line == '\0')
    return;

  if (starts_with(line, "help")) {
    command_help();
  } else if (starts_with(line, "echo ")) {
    vga_write(line + 5);
    vga_putc('\n');
    serial_write(line + 5);
    serial_write("\n");
  } else if (starts_with(line, "clear")) {
    vga_clear();
  } else if (starts_with(line, "about")) {
    command_about();
  } else if (starts_with(line, "halt")) {
    serial_write("halting\n");
    outb(DEBUG_EXIT_PORT, 1);
    halt_forever();
  } else {
    vga_write("unknown command: ");
    vga_write(line);
    vga_write("\ntype help\n");
    serial_write("unknown command\n");
  }
}

static void shell(void) {
  char line[128];
  for (;;) {
    vga_write("voidos> ");
    serial_write("voidos> ");
    read_line(line, sizeof(line));
    run_command(line);
  }
}

void kmain(void) {
  vga_clear();
  serial_init();
  serial_write("\nVoidOS 0.2 booting\n");
  vga_write("VoidOS 0.2\n");
  vga_write("VGA console ready. Keyboard polling ready.\n");
  vga_write("Serial log on COM1.\n\n");
  serial_write("VGA console ready. Keyboard polling ready.\n");
  serial_write("type help for commands\n");
  shell();
}
