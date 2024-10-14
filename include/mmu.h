#pragma once
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"

typedef struct PageTable
{
    PAGE_TABLE_ENTRY_SV39   ptes[1 << 9];
} PageTable;

TCStatus setup_mmu();
TCStatus allocate_pages_any_physical(VIRTUAL_ADDRESS_SV39 virt_addr, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table);
TCStatus allocate_pages(uint64_t virt_addr, PHYSICAL_ADDRESS_SV39 phys_addr, PAGE_TABLE_ENTRY_SV39 pte, PageTable *page_table);
PageTable *get_kernel_pagemap();