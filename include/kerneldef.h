#pragma once
#include "stdint.h"

#ifdef __ASSEMBLER__
#define V2P(a) ((a) - KERNEL_VIRT_BASE_OFFSET)
#define P2V(a) ((a) + KERNEL_VIRT_BASE_OFFSET)
#else
#include <stdint.h>
#define V2P(a) ((uintptr_t)(a) & ~KERNEL_VIRT_BASE_OFFSET)
#define P2V(a) ((uintptr_t)(a) | KERNEL_VIRT_BASE_OFFSET)

#define KB 1024
#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)

#define NUM_CORES       4
#define KERN_STACK_SZ   (4 * KB)
#define PAGE_SZ         (4 * KB)
#define UART_ADDRESS    0x10000000

#define MEMORY_OFFSET   0x80000000
#define PAGE_OFFSET     0xC0000000
#define VIRT_ALLOC_MEM_START (PAGE_OFFSET + (896 * MB))
#define VIRT_ALLOC_MEM_END (VIRT_ALLOC_MEM_START + (64 * MB))
#define PERM_MAPPINGS_MEM_START (VIRT_ALLOC_MEM_END)
#define PERM_MAPPINGS_MEM_END (PERM_MAPPINGS_MEM_START + (64 * MB))

#define VIRT_MEM_END    0xFFFFFFFF

typedef struct PAGE
{
    uint8_t data[PAGE_SZ];
} PAGE;

// Locations of various sections provided by linker script
extern uint64_t _text_start;
extern uint64_t _text_end;
extern uint64_t _global_ptr;
extern uint64_t _rodata_start;
extern uint64_t _rodata_end;
extern uint64_t _data_start;
extern uint64_t _data_end;
extern uint64_t _bss_start;
extern uint64_t _bss_end;
extern uint64_t _kernel_image_end;
extern uint64_t _phys_memory_start;
extern uint64_t _memory_start;
extern uint64_t _memory_end;
extern uint64_t _kern_virt_start;
#endif
