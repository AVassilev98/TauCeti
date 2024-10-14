OUTPUT_ARCH( "riscv" )

ENTRY( _start )

phys_mem_start = 0x80000000;

MEMORY
{
  boot_ram  (wxa) : ORIGIN = phys_mem_start, LENGTH = 128M
  ram  (wxa) : ORIGIN = phys_mem_start, LENGTH = 128M
}

PHDRS
{
  boot PT_LOAD;
  bootdata PT_LOAD;
  bootbss PT_LOAD;
  text PT_LOAD;
  data PT_LOAD;
  bss PT_LOAD;
  rodata PT_LOAD;
}

SECTIONS
{
  . = phys_mem_start;
  value_of_dot_0 = .;

  .boot : {
    *(boot .boot.*) *(.boot .boot.*)
  } > boot_ram : boot
  value_of_dot_1 = .;

  .bootdata : {
    *(bootdata .bootdata.*) *(.bootdata .bootdata.*)
  } > boot_ram : bootdata 
  value_of_dot_2 = .;

  .bootbss : {
    *(bootbss .bootbss.*) *(.bootbss .bootbss.*)
  } > boot_ram : bootbss 

  . = .;
  value_of_dot = .;

  .text ALIGN(4K) : AT(ADDR(.text)) {
    PROVIDE(_text_start = .);
    *(stext .stext.*) *(.text .text.*)
    PROVIDE(_text_end = .);
  } : text

  .rodata ALIGN(4K) : AT(ADDR(.rodata)) {
    PROVIDE(_rodata_start = .);
    *(.srodata .srodata.*) *(.rodata .rodata.*)
    PROVIDE(_rodata_end = .);
  } : rodata

  .data ALIGN(4K) : AT(ADDR(.data)) {
    PROVIDE(_data_start = .);
    *(.sdata .sdata.*) *(.data .data.*)
    PROVIDE(_data_end = .);
  } : data

  .bss ALIGN(4K) : AT(ADDR(.bss)) {
    PROVIDE(_bss_start = .);
    *(.sbss .sbss.*) *(.bss .bss.*)
    PROVIDE(_bss_end = .);
  } : bss

  PROVIDE(_kernel_image_end = .);
  PROVIDE(_memory_start = ORIGIN(ram));
  PROVIDE(_memory_size = LENGTH(ram));
}