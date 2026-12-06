global loader

MAGIC_NUMBER equ 0x1BADB002
FLAGS        equ 0x0
CHECKSUM     equ -MAGIC_NUMBER

section .text
align 4

dd MAGIC_NUMBER
dd FLAGS
dd CHECKSUM

extern kmain

loader:
    mov esp, stack_top

    call kmain

.loop:
    jmp .loop


section .bss
align 16

stack:
    resb 16384

stack_top:
