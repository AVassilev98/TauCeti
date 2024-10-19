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
TCStatus pagesMapToAnyPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table)
{
    return pagesMapToAddrPagingOff(virt_addr, numBytes, 0, pte_val, page_table);
}

TCStatus pagesMapToAddrPagingOff(VIRTUAL_ADDRESS_SV39 virt_addr, size_t numBytes, PHYSICAL_ADDRESS_SV39 phys_addr, PAGE_TABLE_ENTRY_SV39 pte_val, PageTable *page_table)
{
    if (!page_table)
    {
        return STATUS_INVALID_ARG;
    }

    size_t numPages = ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ;
    size_t addrOffset = 0;
    for (uint32_t i = 0; i < numPages; i++, addrOffset += PAGE_SZ)
    {    
        uint64_t tmpVirtAddr = virt_addr + addrOffset;
        uint64_t page_table_indices[] = {
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PGD),
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PMD),
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PT),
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
        }

        uint32_t pte_idx = page_table_indices[NUM_ELEMS(page_table_indices) - 1];
        PAGE_TABLE_ENTRY_SV39 *pte = &it->ptes[pte_idx];
        bool entry_valid = FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _VALID);
        if (entry_valid)
        {
            printf("Error: allocate_pages - Address %p already mapped\n", virt_addr);
            return STATUS_NO_MAPPING;
        }

        uint64_t tmpPhysAddr = phys_addr;
        if (tmpPhysAddr == 0)
        {
            tmpPhysAddr = (PHYSICAL_ADDRESS_SV39)kalloc_physical_frame();
        }
        else
        {
            tmpPhysAddr += addrOffset;
        }
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PGD, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD));
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PMD, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD));
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PT, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT));
        *pte = pte_val;

        printf("Mapping page %p -> %p\n", tmpVirtAddr, tmpPhysAddr);
    }

    return STATUS_OK;
}

PageTable *get_kernel_pagemap()
{
    return &kernel_page_map;
}

TCStatus setUpPageTable(uint64_t *satp_val)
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
        
        TCStatus status = pagesMapToAnyPagingOff(0, 1, pte, &kernel_page_map);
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
        
        TCStatus status = pagesMapToAddrPagingOff(UART_ADDRESS, 1, UART_ADDRESS, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    FIELD_SET_V(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _PPN,
        ((uint64_t)&kernel_page_map) >> FIELD_SIZE(PHYSICAL_ADDRESS_SV39_OFFSET));
    FIELD_SET_V(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _ASID, 1);
    FIELD_SET_C(local_satp_val, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _MODE, _SV39);

    *satp_val = local_satp_val;
    return STATUS_OK;
}

TCStatus mapKernel(uint64_t virtAddr, PageTable *page_table)
{
    uint64_t baseAddress = (uint64_t)(&_text_start);

    // setup .text section
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_text_start);
        printf("text start %p\n", phys_addr_offset);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = virtAddr + (phys_addr_offset - baseAddress);
        uint64_t numBytes = (uint64_t)(&_text_end) - phys_addr_offset;

        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        printf("Allocating Page: %p -> %p, numPages: %d\n", virt_addr_offset, phys_addr_offset, ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ);
        TCStatus status = pagesMapToAddrPagingOff(virt_addr_offset, numBytes, phys_addr_offset, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    // setup .rodata section
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_rodata_start);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = virtAddr + (phys_addr_offset - baseAddress);
        uint64_t numBytes = (uint64_t)(&_rodata_end) - phys_addr_offset;

        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        printf("Allocating Page: %p -> %p, numPages: %d\n", virt_addr_offset, phys_addr_offset, ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ);
        TCStatus status = pagesMapToAddrPagingOff(virt_addr_offset, numBytes, phys_addr_offset, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    //setup .data && .bss sections
    {
        PHYSICAL_ADDRESS_SV39 phys_addr_offset =  (uint64_t)(&_data_start);
        VIRTUAL_ADDRESS_SV39 virt_addr_offset = virtAddr + (phys_addr_offset - baseAddress);
        uint64_t numBytes = (uint64_t)(&_bss_end) - phys_addr_offset;
 
        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        printf("Allocating Page: %p -> %p, numPages: %d\n", virt_addr_offset, phys_addr_offset, ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ);
        TCStatus status = pagesMapToAddrPagingOff(virt_addr_offset, numBytes, phys_addr_offset, pte, &kernel_page_map);
        if (status)
        {
            printf("Error returned: %x", status);
        }
    }

    return STATUS_OK;
}
