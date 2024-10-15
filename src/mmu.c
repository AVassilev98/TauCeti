#include "kalloc.h"
#include "riscv.h"
#include "mmu.h"
#include "regutils.h"
#include "utils.h"
#include "kalloc.h"
#include "string.h"
#include "stdbool.h"
#include "printf.h"

__attribute__((__aligned__(PAGE_SZ))) PageTable kernel_page_map;

TCStatus allocate_pages_any_physical(VIRTUAL_ADDRESS_SV39 virt_addr, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table)
{
    return allocate_pages(virt_addr, 0, pte_val, page_table);
}

TCStatus allocate_pages(VIRTUAL_ADDRESS_SV39 virt_addr, PHYSICAL_ADDRESS_SV39 phys_addr, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table)
{
    if (!page_table)
    {
        return STATUS_INVALID_ARG;
    }

    uint64_t page_table_indices[] = {
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV39, _VPN_PGD),
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV39, _VPN_PMD),
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV39, _VPN_PT),
    };

    PageTable *it = page_table;
    for (uint32_t i = 0; i < NUM_ELEMS(page_table_indices) - 1; i++)
    {
        uint32_t idx = page_table_indices[i];
        PAGE_TABLE_ENTRY_SV39 *pte = &it->ptes[idx];
        bool valid = FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _VALID);

        if (!valid)
        {
            PageTable *child_table = (PageTable *)kalloc_physical_frame();
            printf("Allocated page at address %p\n", child_table);
            memset(child_table->ptes, 0, sizeof(child_table->ptes));

            PHYSICAL_ADDRESS_SV39 child_phys_addr = (PHYSICAL_ADDRESS_SV39)child_table;
            PAGE_TABLE_ENTRY_SV39 child_ptr_entry = (PAGE_TABLE_PTR_SV39)child_table;
            FIELD_SET_V(child_ptr_entry, PAGE_TABLE_ENTRY_SV39, _PPN_PGD, FIELD_GET(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PGD));
            FIELD_SET_V(child_ptr_entry, PAGE_TABLE_ENTRY_SV39, _PPN_PMD, FIELD_GET(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PMD));
            FIELD_SET_V(child_ptr_entry, PAGE_TABLE_ENTRY_SV39, _PPN_PT, FIELD_GET(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PT));
            FIELD_SET_C(child_ptr_entry, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
            it->ptes[idx] = child_ptr_entry;
        }

        // construct physical address from PTE
        PHYSICAL_ADDRESS_SV39 child_phys_addr = 0;
        FIELD_SET_V(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PGD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PGD));
        FIELD_SET_V(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PMD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PMD));
        FIELD_SET_V(child_phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PT, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PT));


        it = (PageTable *)child_phys_addr;
        printf("Iterator is: %p\n", it);
    }

    uint32_t pte_idx = page_table_indices[NUM_ELEMS(page_table_indices) - 1];
    PAGE_TABLE_ENTRY_SV39 *pte = &it->ptes[pte_idx];
    bool entry_valid = FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _VALID);
    if (entry_valid)
    {
        printf("Error: allocate_pages - Address %p already mapped\n", virt_addr);
        return STATUS_NO_MAPPING;
    }

    if (phys_addr == 0)
    {
        phys_addr = (PHYSICAL_ADDRESS_SV39)kalloc_physical_frame();
    }
    FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PGD, FIELD_GET(phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PGD));
    FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PMD, FIELD_GET(phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PMD));
    FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PT, FIELD_GET(phys_addr, PHYSICAL_ADDRESS_SV39, _PPN_PT));
    *pte = pte_val;

    return STATUS_OK;
}

PageTable *get_kernel_pagemap()
{
    return &kernel_page_map;
}

TCStatus setup_mmu(uint64_t *satp_val)
{
    if (!satp_val)
    {
        return STATUS_INVALID_ARG;
    }

    uint64_t local_satp_val = 0;

    // setup NULL page
    {
        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);
        
        TCStatus status = allocate_pages_any_physical(0, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    // map UART
    {
        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);
        
        TCStatus status = allocate_pages(UART_ADDRESS + KERNEL_VIRT_BASE_OFFSET, UART_ADDRESS, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    // setup .text section
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_text_start);
        printf("text start %p\n", phys_addr_offset);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = phys_addr_offset + KERNEL_VIRT_BASE_OFFSET;
        uint64_t num_pages = ((uint64_t)(&_text_end) - phys_addr_offset + PAGE_SZ - 1) / PAGE_SZ;

        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        for (uint64_t i = 0; i < num_pages; i++)
        {
            printf("Allocating Page: %p -> %p\n", virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ));
            TCStatus status = allocate_pages(virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ), pte, &kernel_page_map);
            if (status)
            {
                printf("Error returned: %x", status);
            }
        }
    }

    // setup .rodata section
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_rodata_start);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = phys_addr_offset + KERNEL_VIRT_BASE_OFFSET;
        uint64_t num_pages = ((uint64_t)(&_rodata_end) - phys_addr_offset + PAGE_SZ - 1) / PAGE_SZ;

        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        for (uint64_t i = 0; i < num_pages; i++)
        {
            printf("Allocating Page: %p -> %p\n", virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ));
            TCStatus status = allocate_pages(virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ), pte, &kernel_page_map);
            if (status)
            {
                printf("Error returned: %x", status);
            }
        }
    }

    //setup .data && .bss sections
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_data_start);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = phys_addr_offset + KERNEL_VIRT_BASE_OFFSET;
        uint64_t num_pages = ((uint64_t)(&_bss_end) - phys_addr_offset + PAGE_SZ - 1) / PAGE_SZ;
 
        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        for (uint64_t i = 0; i < num_pages; i++)
        {
            printf("Allocating Page: %p -> %p\n", virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ));
            TCStatus status = allocate_pages(virt_addr_offset + (i * PAGE_SZ), phys_addr_offset + (i * PAGE_SZ), pte, &kernel_page_map);
            if (status)
            {
                printf("Error returned: %x", status);
            }
        }
    }


    FIELD_SET_V(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _PPN,
        ((uint64_t)&kernel_page_map) >> FIELD_SIZE(PHYSICAL_ADDRESS_SV39_OFFSET));
    FIELD_SET_V(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _ASID, 1);
    FIELD_SET_C(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _MODE, _SV39);

    *satp_val = local_satp_val;
    return STATUS_OK;
}
