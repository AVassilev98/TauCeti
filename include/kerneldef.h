#pragma once
#include "stdint.h"

#define KB 1024
#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)

#define NUM_CORES       4
#define KERN_STACK_SZ   (4 * KB)
#define PAGE_SZ         (4 * KB)
#define UART_ADDRESS    0x10000000

typedef struct PAGE
{
    uint8_t data[PAGE_SZ];
} PAGE;

// Locations of various sections provided by linker script
extern char _text_start;
extern char _text_end;
extern char _global_ptr;
extern char _rodata_start;
extern char _rodata_end;
extern char _data_start;
extern char _data_end;
extern char _bss_start;
extern char _bss_end;
extern char _kernel_image_end;

extern char _memory_start;
extern char _memory_end;
