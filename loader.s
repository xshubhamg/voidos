global loader

MAGIC_NUMBER equ 0x1BADB002
FLAGS        equ 0x0
CHECKSUM     equ -MAGIC_NUMBER

section .text
align 4

dd MAGIC_NUMBER
dd FLAGS
dd CHECKSUM

loader:
    mov eax, 0xCAFEBABE

    mov word [0xB8000], 0x0F56
    mov word [0xB8002], 0x0F6F
    mov word [0xB8004], 0x0F69
    mov word [0xB8006], 0x0F64
    mov word [0xB8008], 0x0F4F
    mov word [0xB800A], 0x0F53

.loop:
    jmp .loop
