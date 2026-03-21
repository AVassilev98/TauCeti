#include "kalloc.h"
#include "kerneldef.h"
#include "riscv.h"
#include "mmu.h"
#include "regutils.h"
#include "utils.h"
#include "kalloc.h"
#include "stdbool.h"
#include "printf.h"
#include "limine.h"
#include "exceptions.h"
#include "FCL_memory.h"

extern uintptr_t _region_start_EXECUTABLE;
extern uintptr_t _region_start_LIMINE;
extern uintptr_t _region_end_LIMINE;
extern uintptr_t _region_start_TEXT;
extern uintptr_t _region_end_TEXT;
extern uintptr_t _region_start_RODATA;
extern uintptr_t _region_end_RODATA;
extern uintptr_t _region_start_DATA;
extern uintptr_t _region_end_DATA;
#define LINKER_REGION_OFFSET(regionName) ((size_t)(&_region_start_##regionName) - (size_t)(&_region_start_EXECUTABLE))
#define LINKER_REGION_SIZE(regionName) ((size_t)(&_region_end_##regionName) - (size_t)(&_region_start_##regionName))

size_t s_permanentMappingsFreeAddrOffset = PERM_MAPPINGS_MEM_START_OFFSET;
TCStatus pagesMapToAnyPagingOff(VIRTUAL_ADDRESS_SV48 virt_addr, size_t numBytes, PageSettings pageSettings, PageTable *page_table)
{
    return pagesMapToAddrPagingOff(virt_addr, numBytes, 0, pageSettings, page_table);
}
MMU s_MMU;

TCStatus pagesMapToAddrPagingOff(VIRTUAL_ADDRESS_SV48 virt_addr, size_t numBytes, PHYSICAL_ADDRESS_SV48 phys_addr, PageSettings pageSettings, PageTable *page_table)
{
    if (!page_table)
    {
        return STATUS_INVALID_ARG;
    }

    size_t numPages = ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ;
    size_t addrOffset = 0;
    for (uint64_t i = 0; i < numPages; i++, addrOffset += PAGE_SZ)
    {    
        uint64_t tmpVirtAddr = virt_addr + addrOffset;
        uint64_t page_table_indices[] = {
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PGD),
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PMD),
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PLD),
            FIELD_GET(tmpVirtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PT),
        };


        PageTable *it = page_table;
        for (uint32_t i = 0; i < NUM_ELEMS(page_table_indices) - 1; i++)
        {
            uint32_t idx = page_table_indices[i];
            PAGE_TABLE_ENTRY_SV48 *pte = &it->ptes[idx];
            bool valid = FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _VALID);

            if (!valid)
            {
                PageTable *childTable = (PageTable *)pAllocFrame();
                printf("Allocated page at address %p\n", childTable);
                if (childTable == 0)
                {
                    printf("Oops\n");
                }

                PHYSICAL_ADDRESS_SV48 childPhysAddr = (PHYSICAL_ADDRESS_SV48)childTable;
                PAGE_TABLE_ENTRY_SV48 childPtrEntry = (PAGE_TABLE_PTR_SV48)childTable;
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV48, _PPN_PGD, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD));
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV48, _PPN_PMD, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD));
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV48, _PPN_PLD, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD));
                FIELD_SET_V(childPtrEntry, PAGE_TABLE_ENTRY_SV48, _PPN_PT, FIELD_GET(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT));
                FIELD_SET_C(childPtrEntry, PAGE_TABLE_ENTRY_SV48, _VALID, _YES);
                *pte = childPtrEntry;
            }

            // construct physical address from PTE
            PHYSICAL_ADDRESS_SV48 childPhysAddr = 0;
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
            FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PT));

            it = (PageTable *)(childPhysAddr + getMMU()->hhdmOffset);
        }

        uint64_t pte_idx = page_table_indices[NUM_ELEMS(page_table_indices) - 1];
        PAGE_TABLE_ENTRY_SV48 *pte = &it->ptes[pte_idx];
        bool entry_valid = FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _VALID);
        if (entry_valid)
        {
            printf("Error: allocate_pages - Address %p already mapped\n", virt_addr);
            return STATUS_NO_MAPPING;
        }

        uint64_t tmpPhysAddr = phys_addr;
        if (tmpPhysAddr == 0)
        {
            tmpPhysAddr = (PHYSICAL_ADDRESS_SV48)pAllocFrame();
        }
        else
        {
            tmpPhysAddr += addrOffset;
        }
        PAGE_TABLE_ENTRY_SV48 pteVal = 0UL;


        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _VALID,      true);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _READ,       pageSettings.read);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _WRITE,      pageSettings.write);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _EXECUTE,    pageSettings.execute);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _USER,       pageSettings.user);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _GLOBAL,     pageSettings.global);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _ACCESSED,   true);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _DIRTY,      true);
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _PPN_PGD,    FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD));
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _PPN_PMD,    FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD));
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _PPN_PLD,    FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD));
        FIELD_SET_V(pteVal, PAGE_TABLE_ENTRY_SV48, _PPN_PT,     FIELD_GET(tmpPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT));
        *pte = pteVal;
    }

    return STATUS_OK;
}

static bool isVirtAddrMapped(VIRTUAL_ADDRESS_SV48 virt_addr, PageTable *page_table)
{
    uint64_t page_table_indices[] = {
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV48, _VPN_PGD),
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV48, _VPN_PMD),
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV48, _VPN_PLD),
        FIELD_GET(virt_addr, VIRTUAL_ADDRESS_SV48, _VPN_PT),
    };

    PageTable *it = page_table;
    for (uint32_t i = 0; i < NUM_ELEMS(page_table_indices) - 1; i++)
    {
        PAGE_TABLE_ENTRY_SV48 *pte = &it->ptes[page_table_indices[i]];
        if (!FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _VALID))
            return false;

        PHYSICAL_ADDRESS_SV48 childPhysAddr = 0;
        FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
        FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
        FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
        FIELD_SET_V(childPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT,  FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _PPN_PT));
        it = (PageTable *)(childPhysAddr + getMMU()->hhdmOffset);
    }

    PAGE_TABLE_ENTRY_SV48 *pte = &it->ptes[page_table_indices[NUM_ELEMS(page_table_indices) - 1]];
    return FIELD_GET(*pte, PAGE_TABLE_ENTRY_SV48, _VALID);
}

VIRTUAL_ADDRESS_SV48 mapPhysToUser(PHYSICAL_ADDRESS_SV48 phys_addr, size_t numBytes, PageSettings pageSettings, PageTable *page_table)
{
    size_t numPages = ROUND_UP(numBytes, PAGE_SZ) / PAGE_SZ;

    VIRTUAL_ADDRESS_SV48 candidate = PAGE_SZ; // start above null page
    size_t contiguous = 0;

    while (candidate + PAGE_SZ * numPages <= getMMU()->hhdmOffset)
    {
        if (isVirtAddrMapped(candidate + contiguous * PAGE_SZ, page_table))
        {
            candidate += (contiguous + 1) * PAGE_SZ;
            contiguous = 0;
        }
        else
        {
            contiguous++;
            if (contiguous == numPages)
            {
                pageSettings.user = true;
                TCStatus status = STATUS_OK;
                if (phys_addr == 0)
                {
                    status = pagesMapToAnyPagingOff(candidate, numBytes, pageSettings, page_table);
                }
                else
                {
                    status = pagesMapToAddrPagingOff(candidate, numBytes, phys_addr, pageSettings, page_table);
                }
                return status == STATUS_OK ? candidate : 0;
            }
        }
    }

    printf("mapPhysToUser: no free user virtual address range of size %zu\n", numBytes);
    return 0;
}

VIRTUAL_ADDRESS_SV48 mapAnyToUser(size_t numBytes, PageSettings pageSettings, PageTable *page_table)
{
    return mapPhysToUser(0, numBytes, pageSettings, page_table);
}


PageTable *getKernelPageTable()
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

    PageSettings dmaPageSettings = {
        .read = true,
        .write = true,
        .global = true
    };

    pagesMapToAddrPagingOff((uint64_t)virtPtr, PAGE_RND_UP(bytes), (PHYSICAL_ADDRESS_SV48)phys_addr, dmaPageSettings, getKernelPageTable());
    return virtPtr;
}

static uint64_t signExtendAddr(uint64_t addr)
{
    if ((addr & BIT_SET(FIELD_EXTENT(PHYSICAL_ADDRESS_SV48_PPN_PGD))) == 0)
    {
        return addr;
    }
    return addr | FIELD_SHIFTMASK(63:FIELD_EXTENT(PHYSICAL_ADDRESS_SV48_PPN_PGD));
}

void dumpPageTable(MMU *mmu, PageTable *pageTable)
{
    for (uint16_t i = 0; i < (1 << 9); i++)
    {
        if (pageTable->ptes[i] == 0) continue;
        uint64_t pmdPhysAddr = 0;
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
        FIELD_SET_V(pmdPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT, FIELD_GET(pageTable->ptes[i], PAGE_TABLE_ENTRY_SV48, _PPN_PT));
        PageTable *pmd = (PageTable *)(pmdPhysAddr + mmu->hhdmOffset);
        for(uint64_t j = 0; j < (1 << 9); j++)
        {
            if (pmd->ptes[j] == 0) continue;
            uint64_t pltPhysAddr = 0;
            FIELD_SET_V(pltPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
            FIELD_SET_V(pltPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
            FIELD_SET_V(pltPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
            FIELD_SET_V(pltPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT, FIELD_GET(pmd->ptes[j], PAGE_TABLE_ENTRY_SV48, _PPN_PT));
            PageTable *plt = (PageTable *)(pltPhysAddr + mmu->hhdmOffset);
            for(uint64_t k = 0; k < (1 << 9); k++)
            {
                if (plt->ptes[k] == 0) continue;
                uint64_t ptPhysAddr = 0;
                FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(plt->ptes[k], PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
                FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(plt->ptes[k], PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
                FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(plt->ptes[k], PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
                FIELD_SET_V(ptPhysAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT, FIELD_GET(plt->ptes[k], PAGE_TABLE_ENTRY_SV48, _PPN_PT));
            PageTable *pt = (PageTable *)(ptPhysAddr + mmu->hhdmOffset);

                for(uint64_t l = 0; l < (1 << 9); l++)
                {
                    if ((pt->ptes[k] & FIELD_SHIFTMASK(PAGE_TABLE_ENTRY_SV48_VALID)) == PAGE_TABLE_ENTRY_SV48_VALID_NO)
                    {
                        continue;
                    }

                    uint64_t virtAddr = 0;
                    FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PGD, i);
                    FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PMD, j);
                    FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PLD, k);
                    FIELD_SET_V(virtAddr, VIRTUAL_ADDRESS_SV48, _VPN_PT, l);
                    virtAddr = signExtendAddr(virtAddr);

                    PHYSICAL_ADDRESS_SV48 physAddr = 0;
                    FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV48, _PPN_PGD, FIELD_GET(pt->ptes[l], PAGE_TABLE_ENTRY_SV48, _PPN_PGD));
                    FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV48, _PPN_PMD, FIELD_GET(pt->ptes[l], PAGE_TABLE_ENTRY_SV48, _PPN_PMD));
                    FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV48, _PPN_PLD, FIELD_GET(pt->ptes[l], PAGE_TABLE_ENTRY_SV48, _PPN_PLD));
                    FIELD_SET_V(physAddr, PHYSICAL_ADDRESS_SV48, _PPN_PT, FIELD_GET(pt->ptes[l], PAGE_TABLE_ENTRY_SV48, _PPN_PT));
                    printf("Mapping VirtAddr -> PhysAddr: %llx -> %llx\n", virtAddr, physAddr);

                }
            }
        }
    }
}

void dumpPage(PAGE *physPage)
{
    PAGE *virtPage = (PAGE *)(((uint8_t *)physPage) + getMMU()->hhdmOffset);

    for (size_t i = 0; i < 4096; i += 64)
    {
        printf("%4x ", i);
        for (size_t j = 0; j < 64; j++)
        {
            printf("%02hhx", virtPage->data[i + j]);
            if ((j + 1) % 4 == 0)
            {
                printf(" ");
            }
        }
        printf("%4x \n", i);
    }
}

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST,
    .revision = 0,
    .response = NULL
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_executable_address_request executable_address_request = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST,
    .revision = 0,
    .response = NULL,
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
    .mode = LIMINE_PAGING_MODE_RISCV_SV48,
    .max_mode = LIMINE_PAGING_MODE_RISCV_SV48,
    .min_mode = LIMINE_PAGING_MODE_RISCV_SV48,
};

void createDirectMappedPageTable(uintptr_t hhdmAddress, PageTable *kernelPageTable)
{
    PageSettings rwPage = {.read = true, .write = true, .global = true};
    PageSettings rePage = {.read = true, .execute = true, .global = true};
    PageSettings roPage = {.read = true, .write = false, .global = true};

    for (size_t i = 0; i < s_MMU.usableMemoryRangeCount; i++)
    {
        pagesMapToAddrPagingOff(
            hhdmAddress + s_MMU.usableMemoryRanges[i].offset,
            s_MMU.usableMemoryRanges[i].size,
            s_MMU.usableMemoryRanges[i].offset,
            rwPage,
            kernelPageTable
        );
    }

    pagesMapToAddrPagingOff(
        executable_address_request.response->virtual_base + LINKER_REGION_OFFSET(LIMINE),
        LINKER_REGION_SIZE(LIMINE),
        executable_address_request.response->physical_base + LINKER_REGION_OFFSET(LIMINE),
        roPage,
        kernelPageTable
    );
    pagesMapToAddrPagingOff(
        executable_address_request.response->virtual_base + LINKER_REGION_OFFSET(TEXT),
        LINKER_REGION_SIZE(TEXT),
        executable_address_request.response->physical_base + LINKER_REGION_OFFSET(TEXT),
        rePage,
        kernelPageTable
    );
    pagesMapToAddrPagingOff(
        executable_address_request.response->virtual_base + LINKER_REGION_OFFSET(RODATA),
        LINKER_REGION_SIZE(RODATA),
        executable_address_request.response->physical_base + LINKER_REGION_OFFSET(RODATA),
        roPage,
        kernelPageTable
    );
    pagesMapToAddrPagingOff(
        executable_address_request.response->virtual_base + LINKER_REGION_OFFSET(DATA),
        LINKER_REGION_SIZE(DATA),
        executable_address_request.response->physical_base + LINKER_REGION_OFFSET(DATA),
        rwPage,
        kernelPageTable
    );

}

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
            s_MMU.usableMemoryRanges[s_MMU.usableMemoryRangeCount] = (memMapEntry){
                .offset = memmapEntry->base,
                .size = memmapEntry->length
            };
            s_MMU.usableMemoryRangeCount++;
        }
        else if (memmapEntry->type == LIMINE_MEMMAP_EXECUTABLE_AND_MODULES)
        {
            s_MMU.kernelPhysicalMemoryRange = (memMapEntry){
                .offset = executable_address_request.response->physical_base,
                .size = memmapEntry->length
            };
            s_MMU.kernelVirtualMemoryRange = (memMapEntry){
                .offset = executable_address_request.response->virtual_base,
                .size = memmapEntry->length
            };
        }
    }

    // Switch to our page table
    uint64_t satpVal = 0;
    GET_CSR_REG(SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, satpVal);
    uint64_t kPageTablePhysOffset = FIELD_GET(satpVal, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _PPN) << FIELD_SIZE(PHYSICAL_ADDRESS_SV48_OFFSET);
    s_MMU.kPageTableVirt = (PageTable *)(kPageTablePhysOffset + hhdmOffset);
}

MMU *getMMU()
{
    return &s_MMU;
}

TCStatus mapKernelIntoPageTable(PageTable *pageTable)
{
    PageTable *kPageTable = getKernelPageTable();
    for (size_t i = 0; i < sizeof(pageTable->ptes) / sizeof(pageTable->ptes[0]); i++)
    {
        pageTable->ptes[i] = kPageTable->ptes[i];
    }

    return STATUS_OK;
}


TCStatus swapPageTable(PageTable *newPageTable)
{
    uintptr_t physAddr = ((uintptr_t)newPageTable) - s_MMU.hhdmOffset;
    uint64_t satpVal = 0;
    FIELD_SET_C(satpVal, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _MODE, _SV48);
    FIELD_SET_V(satpVal, SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, _PPN, physAddr >> 12);

    asm volatile("sfence.vma");
    SET_CSR_REG(SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, satpVal);
    asm volatile("sfence.vma");

    return STATUS_OK;
}
