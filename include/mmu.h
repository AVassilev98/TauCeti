#pragma once
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"

typedef struct PageTable
{
    PAGE_TABLE_ENTRY_SV39   ptes[1 << 9];
} PageTable;

#define _vaddr(addr) (addr + ((size_t)&_memory_start - (size_t)&_phys_memory_start))
#define _paddr(addr) (addr - ((size_t)&_memory_start - (size_t)&_phys_memory_start))

void m_enablePaging();
TCStatus pagesMapToAnyPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table);
TCStatus pagesMapToAddrPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PHYSICAL_ADDRESS_SV39 phys_addr, PAGE_TABLE_ENTRY_SV39 pte, PageTable *page_table);
// TCStatus ioRemap(VIRTUAL_ADDRESS_SV39 physAddr, size_t numBytes);
PageTable *get_kernel_pagemap();

void enablePaging();
void *mapDmaDevice(volatile void *phys_addr, size_t bytes);
