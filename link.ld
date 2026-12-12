/*
 * link.ld - Linker script for Raspberry Pi Zero WH (BCM2835, ARM1176JZF-S)
 *
 * The GPU firmware (start.elf) loads kernel.img at 0x8000 and jumps to it.
 * We run without MMU, so the exception vectors are copied to 0x00000000 at
 * boot time (see src/boot.S).
 */

ENTRY(_start)

SECTIONS
{
    . = 0x8000;

    __start = .;

    .text : {
        KEEP(*(.text.init))
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        __bss_end = .;
    }

    . = ALIGN(4096);
    __end = .;
}
