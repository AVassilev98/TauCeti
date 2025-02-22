#pragma once
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"
#include "limine.h"

typedef struct PageTable
{
    PAGE_TABLE_ENTRY_SV39   ptes[1 << 9];
} PageTable;

typedef struct  {
    uint64_t offset;
    uint64_t size;
} memMapEntry;

#define MAX_USABLE_MEMORY_ENTRIES 256
typedef struct 
{
    struct limine_memmap_entry **bootTimeMemoryMaps;
    uint64_t numBootTimeEntries;
    memMapEntry usableMemoryRanges[MAX_USABLE_MEMORY_ENTRIES];
    uint64_t usableMemoryRangeCount;

    uint64_t hhdmOffset;
    PageTable *kPageTableVirt;
} MMU;
void initializeMMU();
MMU *getMMU();

TCStatus pagesMapToAnyPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table);
TCStatus pagesMapToAddrPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PHYSICAL_ADDRESS_SV39 phys_addr, PAGE_TABLE_ENTRY_SV39 pte, PageTable *page_table);
PageTable *get_kernel_pagemap();

void enablePaging();
void *mapDmaDevice(volatile void *phys_addr, size_t bytes);
