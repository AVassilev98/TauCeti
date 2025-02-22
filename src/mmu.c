#include "kalloc.h"
#include "kerneldef.h"
#include "riscv.h"
#include "mmu.h"
#include "regutils.h"
#include "utils.h"
#include "kalloc.h"
#include "string.h"
#include "stdbool.h"
#include "printf.h"
#include "limine.h"

size_t s_permanentMappingsFreeAddrOffset = PERM_MAPPINGS_MEM_START_OFFSET;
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
                PageTable *childTable = (PageTable *)pAllocFrame();
                printf("Allocated page at address %p\n", childTable);
                PageTable *childTableVirt = (PageTable *)((uintptr_t)childTable + getMMU()->hhdmOffset);
                memset(childTableVirt->ptes, 0, sizeof(childTableVirt->ptes));

                PHYSICAL_ADDRESS_SV39 childPhysAddr = (PHYSICAL_ADDRESS_SV39)childTable;
                PAGE_TABLE_ENTRY_SV39 childPtrEntry = (PAGE_TABLE_PTR_SV39)childTable;
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV39, _PPN_PGD, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD));
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV39, _PPN_PMD, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD));
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV39, _PPN_PT, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT));
                FIELD_SET_C(childPtrEntry, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
                *pte = childPtrEntry;
            }

            // construct physical address from PTE
            PHYSICAL_ADDRESS_SV39 childPhysAddr = 0;
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PGD));
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PMD));
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV39, _PPN_PT));

            it = (PageTable *)(childPhysAddr + getMMU()->hhdmOffset);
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
            tmpPhysAddr = (PHYSICAL_ADDRESS_SV39)pAllocFrame();
        }
        else
        {
            tmpPhysAddr += addrOffset;
        }
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PGD, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD));
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PMD, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD));
        FIELD_SET_V(pte_val, PAGE_TABLE_ENTRY_SV39, _PPN_PT, FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT));
        *pte = pte_val;
    }

    return STATUS_OK;
}

PageTable *get_kernel_pagemap()
{
    return getMMU()->kPageTableVirt;
}

void *mapDmaDevice(volatile void *phys_addr, size_t bytes)
{
    if (PERM_MAPPINGS_MEM_END_OFFSET - s_permanentMappingsFreeAddrOffset < bytes)
    {
        printf("Cannot map device, not enough space!\n");
        return NULL;
    }
    void *virtPtr = (void *)(getMMU()->hhdmOffset + s_permanentMappingsFreeAddrOffset);
    s_permanentMappingsFreeAddrOffset += PAGE_RND_UP(bytes);

    PAGE_TABLE_ENTRY_SV39 pte = 0;
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _YES);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
    FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);


    pagesMapToAddrPagingOff((uint64_t)virtPtr, PAGE_RND_UP(bytes), (PHYSICAL_ADDRESS_SV39)phys_addr, pte, get_kernel_pagemap());
    return virtPtr;
}

static uint64_t signExtendAddr(uint64_t addr)
{
    if ((addr & BIT_SET(FIELD_EXTENT(PHYSICAL_ADDRESS_SV39_PPN_PGD))) == 0)
    {
        return addr;
    }
    return addr | FIELD_SHIFTMASK(63:FIELD_EXTENT(PHYSICAL_ADDRESS_SV39_PPN_PGD));
}

void dumpPageTable(MMU *mmu, PageTable *pageTable)
{
    for (uint16_t i = 0; i < (1 << 9); i++)
    {
        if (pageTable->ptes[i] == 0) continue;
        uint64_t pmdPhysAddr = 0;
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV39, _PPN_PGD));
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV39, _PPN_PMD));
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV39, _PPN_PT));
        PageTable *pmd = (PageTable *)(pmdPhysAddr + mmu->hhdmOffset);
        for(uint64_t j = 0; j < (1 << 9); j++)
        {
            if (pmd->ptes[j] == 0) continue;
            uint64_t ptPhysAddr = 0;
            FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV39, _PPN_PGD));
            FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV39, _PPN_PMD));
            FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV39, _PPN_PT));
            PageTable *pt = (PageTable *)(pmdPhysAddr + mmu->hhdmOffset);
            for(uint64_t k = 0; k < (1 << 9); k++)
            {
                if ((pt->ptes[k] & FIELD_SHIFTMASK(PAGE_TABLE_ENTRY_SV39_VALID)) == PAGE_TABLE_ENTRY_SV39_VALID_NO)
                {
                    continue;
                }
                uint64_t virtAddr = 0;
                FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PGD, i);
                FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PMD, j);
                FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV39, _VPN_PT, k);
                virtAddr = signExtendAddr(virtAddr);

                PHYSICAL_ADDRESS_SV39 physAddr = 0;
                FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV39, _PPN_PGD, FIELD_GET(pt->ptes[k], PAGE_TABLE_ENTRY_SV39, _PPN_PGD));
                FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV39, _PPN_PMD, FIELD_GET(pt->ptes[k], PAGE_TABLE_ENTRY_SV39, _PPN_PMD));
                FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV39, _PPN_PT, FIELD_GET(pt->ptes[k], PAGE_TABLE_ENTRY_SV39, _PPN_PT));
                printf("Mapping VirtAddr -> PhysAddr: %llx -> %llx\n", virtAddr, physAddr);
            }

        }
    }
}

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST,
    .revision = 0,
    .response = NULL
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST,
    .revision = 0,
    .response = NULL
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_paging_mode_request paging_mode_request = {
    .id = LIMINE_PAGING_MODE_REQUEST,
    .revision = 0,
    .response = NULL,
    .mode = LIMINE_PAGING_MODE_RISCV_SV39,
    .min_mode = LIMINE_PAGING_MODE_RISCV_SV39,
    .max_mode = LIMINE_PAGING_MODE_RISCV_SV39,
};

MMU s_MMU;
void initializeMMU()
{
    s_MMU.hhdmOffset = hhdm_request.response->offset;
    s_MMU.usableMemoryRangeCount = 0;
    s_MMU.bootTimeMemoryMaps = memmap_request.response->entries;
    s_MMU.numBootTimeEntries = memmap_request.response->entry_count;

    if (paging_mode_request.response->mode != paging_mode_request.mode)
    {
        printf("Limine could not provide the Requested Paging Mode %d -- Received %d\n",
            paging_mode_request.mode,
            paging_mode_request.response->mode);
        asm volatile ("wfi");
    }

    uint64_t hhdmOffset = hhdm_request.response->offset;
    uint64_t memmapCount = memmap_request.response->entry_count;

    static const char *mappingTypes[] = {
        [LIMINE_MEMMAP_USABLE] = STRINGIFY(LIMINE_MEMMAP_USABLE),
        [LIMINE_MEMMAP_RESERVED] = STRINGIFY(LIMINE_MEMMAP_RESERVED),
        [LIMINE_MEMMAP_ACPI_RECLAIMABLE] = STRINGIFY(LIMINE_MEMMAP_ACPI_RECLAIMABLE),
        [LIMINE_MEMMAP_ACPI_NVS] = STRINGIFY(LIMINE_MEMMAP_ACPI_NVS),
        [LIMINE_MEMMAP_BAD_MEMORY] = STRINGIFY(LIMINE_MEMMAP_BAD_MEMORY),
        [LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE] = STRINGIFY(LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE),
        #if LIMINE_API_REVISION >= 2
        [LIMINE_MEMMAP_EXECUTABLE_AND_MODULES] = STRINGIFY(LIMINE_MEMMAP_EXECUTABLE_AND_MODULES),
        #else
        [LIMINE_MEMMAP_KERNEL_AND_MODULES] = STRINGIFY(LIMINE_MEMMAP_KERNEL_AND_MODULES),
        #endif
        [LIMINE_MEMMAP_FRAMEBUFFER] = STRINGIFY(LIMINE_MEMMAP_FRAMEBUFFER),
    };

    printf("TauCeti OS Loaded at address: %p\n\n", hhdmOffset);
    for (uint64_t i = 0; i < memmapCount; i++)
    {
        struct limine_memmap_entry *memmapEntry = memmap_request.response->entries[i];
        printf("Mapping: %p -> %p ::: %p ::: %s\n", memmapEntry->base, memmapEntry->base + memmapEntry->length, memmapEntry->length, mappingTypes[memmapEntry->type]);

        if (memmapEntry->type == LIMINE_MEMMAP_USABLE)
        {
            s_MMU.usableMemoryRanges[s_MMU.usableMemoryRangeCount].offset = memmapEntry->base;
            s_MMU.usableMemoryRanges[s_MMU.usableMemoryRangeCount].size = memmapEntry->length;
            s_MMU.usableMemoryRangeCount++;
        }
    }

    uint64_t satpVal = 0;
    GET_CSR_REG(SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, satpVal);
    uint64_t kPageTablePhysOffset = FIELD_GET(satpVal, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _PPN) << FIELD_SIZE(PHYSICAL_ADDRESS_SV39_OFFSET);
    s_MMU.kPageTableVirt = (PageTable *)(kPageTablePhysOffset + hhdmOffset);
    // dumpPageTable(&s_MMU, s_MMU.kPageTableVirt);

    // uint64_t baseAddr = 0x80000000;
    // for (uint64_t i = 0; i < 128 *MB; i += PAGE_SZ)
    // {
    //     uint64_t virtAddr = baseAddr + s_MMU.hhdmOffset;
    //     uint64_t *data = (uint64_t *)virtAddr;
    //     printf("Testing address %p - value: %llx\n", virtAddr, *data);
    // }
}

MMU *getMMU()
{
    return &s_MMU;
}


