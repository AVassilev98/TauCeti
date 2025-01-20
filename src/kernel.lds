OUTPUT_ARCH( "riscv" )

ENTRY( _start )

phys_mem_start = 0x80000000;
virt_mem_start = 0xC0000000;
virt_mem_offset = virt_mem_start - phys_mem_start;

PROVIDE(_phys_memory_start = phys_mem_start);
PROVIDE(_memory_start = virt_mem_start);
PROVIDE(_memory_end = virt_mem_start + LENGTH(ram));
PROVIDE(_kern_virt_start = virt_mem_start + virt_mem_offset);

MEMORY
{
  ram  (wxa) : ORIGIN = phys_mem_start, LENGTH = 128M
}

PHDRS
{
  text PT_LOAD;
  data PT_LOAD;
  bss PT_LOAD;
  rodata PT_LOAD;
}

SECTIONS
{
  . = phys_mem_start;
  . += virt_mem_offset;

  .text ALIGN(4K) : AT(ADDR(.text) - virt_mem_offset) {
    PROVIDE(_text_start = .);
    *(stext .stext.*) *(.text .text.*)
    PROVIDE(_text_end = .);
  } : text

  .rodata ALIGN(4K) : AT(ADDR(.rodata) - virt_mem_offset) {
    PROVIDE(_rodata_start = .);
    *(.srodata .srodata.*) *(.rodata .rodata.*)
    PROVIDE(_rodata_end = .);
  } : rodata

  .data ALIGN(4K) : AT(ADDR(.data) - virt_mem_offset) {
    PROVIDE(_data_start = .);
    *(.sdata .sdata.*) *(.data .data.*)
    PROVIDE(_data_end = .);
  } : data

  .bss ALIGN(4K) : AT(ADDR(.bss) - virt_mem_offset) {
    PROVIDE(_bss_start = .);
    *(.sbss .sbss.*) *(.bss .bss.*)
    PROVIDE(_bss_end = .);
  } : bss

  PROVIDE(_kernel_image_end = .);
}