/* PROTON 32-bit kernel — loaded at 1 MiB by GRUB (Multiboot). */

ENTRY(_start)

SECTIONS
{
    . = 0x00100000;

    _kernel_start = .;

    .text ALIGN(4) :
    {
        *(.text .text.*)
    }

    .rodata ALIGN(4) :
    {
        *(.rodata*)
    }

    .data ALIGN(4) :
    {
        *(.data*)
    }

    .bss ALIGN(16) :
    {
        _bss_start = .;
        *(.bss*)
        *(COMMON)
        _bss_end = .;
    }

    _kernel_end = .;
}
