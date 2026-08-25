/* El Torito GRUB-style loader — linked at physical 0x7C00. */

ENTRY(_start)

SECTIONS
{
    . = 0x7C00;

    .text : {
        *(.text16)
        *(.text)
        *(.text.*)
    }

    .rodata : {
        *(.rodata)
        *(.rodata.*)
    }

    .data : {
        *(.data)
        *(.data.*)
    }

    _loader_end = .;
    ASSERT(_loader_end <= 0x7C00 + 0x3FF0, "GRUB loader overflowed 16 KiB pad")

    . = 0x7C00 + 0x3FF0;

    .header : {
        KEEP(*(.header))
    }

    . = 0x7C00 + 0x4000;

    . = 0x60000;
    .bss (NOLOAD) : {
        *(.bss)
        *(COMMON)
        . = ALIGN(16);
        _stack_bottom = .;
        . += 0x4000;
        _stack_top = .;
    }
}
