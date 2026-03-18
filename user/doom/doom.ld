ENTRY(_start)

SECTIONS
{
    . = 0x1000000;

    .text : {
        *(.text .text.*)
    }

    .rodata : {
        *(.rodata .rodata.*)
    }

    .data : {
        *(.data .data.*)
    }

    .bss : {
        *(.bss .bss.*)
        *(.sbss .sbss.*)
        *(COMMON)
        /* malloc.c starts the heap at &_end and bumps up 16MB.
           Reserve that space here so the ELF loader maps it. */
        _end = .;
        . = . + 16M;
    }

    /DISCARD/ : {
        *(.eh_frame)
        *(.comment)
    }
}
