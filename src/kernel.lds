OUTPUT_FORMAT(elf64-littleriscv)
ENTRY(main)

PHDRS
{
    limine_requests PT_LOAD;
    text PT_LOAD;
    rodata PT_LOAD;
    data PT_LOAD;
}

SECTIONS
{
    . = 0xffffffff80000000;
    PROVIDE(_region_start_EXECUTABLE = .);

    PROVIDE(_region_start_LIMINE = .);
    .limine_requests : {
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
    } :limine_requests
    PROVIDE(_region_end_LIMINE = .);

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    PROVIDE(_region_start_TEXT = .);
    .text : {
        *(.text .text.*)
    } :text
    PROVIDE(_region_end_TEXT = .);

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    PROVIDE(_region_start_RODATA = .);
    .rodata : {
        *(.rodata .rodata.*)
    } :rodata
    PROVIDE(_region_end_RODATA = .);

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    PROVIDE(_region_start_DATA = .);
    .data : {
        *(.data .data.*)
        *(.sdata .sdata.*)
    } :data

    .bss : {
        *(.sbss .sbss.*)
        *(.bss .bss.*)
        *(COMMON)
    } :data
    PROVIDE(_region_end_DATA = .);

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note .note.*)
    }
}