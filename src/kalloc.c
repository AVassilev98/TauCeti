#include "kalloc.h"
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"
#include "stddef.h"
#include "stdbool.h"
#include "printf.h"
#include "regutils.h"
#include "mmu.h"
#include "FCL_memory.h"

#define USED_BLOCK_MAGIC_VAL 0xfedcba91

typedef struct PhysicalMemoryAllocatorRange
{
    uintptr_t startAddress;
    uintptr_t endAddress;
    size_t numAvailablePages;
    uint8_t *pageAllocationsBitVec;
    size_t pageAllocationsBitVecSize;    
} PhysicalMemoryAllocatorRange;

typedef struct PhysicalMemoryAllocator
{
    PhysicalMemoryAllocatorRange allocationRanges[MAX_USABLE_MEMORY_ENTRIES];
    size_t numAllocationRanges;
} PhysicalMemoryAllocator;
static PhysicalMemoryAllocator s_physMemAllocator;

typedef struct VirtMemoryAllocation
{
    size_t size;
    struct VirtMemoryAllocation *prev;
    union {
        struct VirtMemoryAllocation *next;
        size_t startAddr;
    };
    uint8_t data[];
} VirtMemoryAllocation;
#define MINIMUM_ALLOCATION (32)

static VirtMemoryAllocation freeHeadSentinel;
static VirtMemoryAllocation freeTailSentinel;
static VirtMemoryAllocation usedHeadSentinel;
static VirtMemoryAllocation usedTailSentinel;

void dump_list(VirtMemoryAllocation *list_begin, VirtMemoryAllocation *list_end)
{
    VirtMemoryAllocation *list_it = list_begin->next;
    while (list_it != list_end)
    {
        if (list_it->next->prev != list_it)
        {
            printf("list_it->next->prev != list_it!!\n");
            break;
        }
        if (list_it->prev->next != list_it)
        {
            printf("list_it->prev->next != list_it\n");
            break;
        }
        printf("{ %p, %llu } -> ", list_it, list_it->size);
        list_it = list_it->next;
    }
    printf("\n");
}

void *vmalloc(size_t bytes)
{
    size_t allocationSize = max(bytes, MINIMUM_ALLOCATION) + sizeof(VirtMemoryAllocation);

    // Find free virtual memory range
    VirtMemoryAllocation *freeMemBlock = &freeHeadSentinel;
    while (freeMemBlock && (freeMemBlock->size < allocationSize))
    {
        freeMemBlock = freeMemBlock->next;
    }
    if (!freeMemBlock)
    {
        return NULL;
    }

    VirtMemoryAllocation *allocation = NULL;
    if (freeMemBlock == &freeTailSentinel)
    {
        PageSettings pageSettings = {
            .read = true,
            .write = true,
            .global = true
        };

        pagesMapToAnyPagingOff(freeTailSentinel.startAddr, PAGE_RND_UP(allocationSize), pageSettings, getKernelPageTable());
        VirtMemoryAllocation *mappedBlock = (VirtMemoryAllocation *)freeTailSentinel.startAddr;
        
        mappedBlock->size = PAGE_RND_UP(allocationSize);
        mappedBlock->prev = freeTailSentinel.prev;
        mappedBlock->next = &freeTailSentinel;
        mappedBlock->prev->next = mappedBlock;
        mappedBlock->next->prev = mappedBlock;

        freeTailSentinel.size -= PAGE_RND_UP(allocationSize);
        freeTailSentinel.startAddr += PAGE_RND_UP(allocationSize);
        freeMemBlock = mappedBlock;
    }

    size_t remainingFree = freeMemBlock->size - allocationSize;
    VirtMemoryAllocation *newFreeBlock = NULL;
    if (remainingFree >= (MINIMUM_ALLOCATION + sizeof(VirtMemoryAllocation)))
    {
        newFreeBlock = (VirtMemoryAllocation *)((size_t)freeMemBlock + allocationSize);
        newFreeBlock->size = remainingFree;
        freeMemBlock->size = allocationSize;

        // slot in the newFreeBlock into the free list
        freeMemBlock->prev->next = newFreeBlock;
        freeMemBlock->next->prev = newFreeBlock;
        newFreeBlock->prev = freeMemBlock->prev;
        newFreeBlock->next = freeMemBlock->next;
    }
    else
    {
        freeMemBlock->prev->next = freeMemBlock->next;
        freeMemBlock->next->prev = freeMemBlock->prev;
    }
    allocation = freeMemBlock;

    // slot in allocation into the used list
    VirtMemoryAllocation *usedListIterator = usedHeadSentinel.next;
    while (usedListIterator != &usedTailSentinel && (size_t)allocation > (size_t)usedListIterator)
    {
        usedListIterator = usedListIterator->next;
    }
    allocation->next = usedListIterator;
    allocation->prev = usedListIterator->prev;
    usedListIterator->prev->next = allocation;
    usedListIterator->prev = allocation;

    // printf("Allocated %llu bytes\n", bytes);
    // dump_list(&freeHeadSentinel, &freeTailSentinel);
    // dump_list(&usedHeadSentinel, &usedTailSentinel);

    return allocation->data;
}

void vfree(void *ptr)
{
    VirtMemoryAllocation *allocation = (VirtMemoryAllocation *)((size_t)ptr - offsetof(VirtMemoryAllocation, data));
    allocation->prev->next = allocation->next;
    allocation->next->prev = allocation->prev;

    VirtMemoryAllocation *freeListIterator = freeHeadSentinel.next;
    while ((size_t)allocation > (size_t)freeListIterator && freeListIterator != &freeTailSentinel)
    {
        freeListIterator = freeListIterator->next;
    }

    VirtMemoryAllocation *leftNode = freeListIterator->prev;
    VirtMemoryAllocation *rightNode = freeListIterator;

    bool mergeLeft =    (leftNode != &freeHeadSentinel) &&
                        ((size_t)leftNode + leftNode->size >= (size_t)allocation);
    bool mergeRight =   (freeListIterator != &freeTailSentinel) &&
                        ((size_t)allocation + allocation->size >= (size_t)rightNode);

    if (mergeLeft && mergeRight)
    {
        leftNode->size += allocation->size + rightNode->size;
        leftNode->next = rightNode->next;
        rightNode->next->prev = leftNode;
    }
    else if (mergeLeft)
    {
        leftNode->size += allocation->size;
    }
    else if (mergeRight)
    {
        allocation->size += rightNode->size;
        leftNode->next = allocation;
        rightNode->next->prev = allocation;
        allocation->next = rightNode->next;
        allocation->prev = rightNode->prev;
    }
    else
    {
        rightNode->prev = allocation;
        leftNode->next = allocation;
        allocation->prev = leftNode;
        allocation->next = rightNode;
    }

    // printf("freed %p\n", ptr);
    // dump_list(&freeHeadSentinel, &freeTailSentinel);
    // dump_list(&usedHeadSentinel, &usedTailSentinel);

}

void initAllocator()
{
    freeHeadSentinel.prev = NULL;
    freeHeadSentinel.next = &freeTailSentinel;
    freeHeadSentinel.size = 0;
    freeTailSentinel.prev = &freeHeadSentinel;
    freeTailSentinel.startAddr = getMMU()->hhdmOffset + (896 * MB);
    freeTailSentinel.size = 64 * MB;

    usedHeadSentinel.prev = NULL;
    usedHeadSentinel.next = &usedTailSentinel;
    usedHeadSentinel.size = 0;
    usedTailSentinel.prev = &usedHeadSentinel;
    usedTailSentinel.next = NULL;
    usedTailSentinel.size = 0;
}

static void setBit(uint8_t *bits, uint32_t bitPos, bool val)
{
    uint32_t bytePos = bitPos / 8;
    uint8_t bitInBytePos = bitPos % 8;
    uint32_t mask = 0x1 << bitInBytePos;
    if (val == true)
    {
        bits[bytePos] |= mask;
    }
    else
    {
        bits[bytePos] &= ~mask;
    }
}

static void setBits(uint8_t *bits, uint32_t startBit, uint32_t numBits, bool val)
{
    for (int i = startBit; i < numBits; i++)
    {
        // TODO: Don't call this slow function
        setBit(bits, i, val);
    }
}

void initPhysicalMemoryAllocator()
{
    MMU *mmu = getMMU();
    size_t totalRequiredSizeBytes = 0;
    s_physMemAllocator.numAllocationRanges = mmu->usableMemoryRangeCount;

    for (size_t i = 0; i < mmu->usableMemoryRangeCount; i++)
    {
        size_t rangeSize = mmu->usableMemoryRanges[i].size;
        size_t rangeNumPages = PAGE_RND_DWN(rangeSize) / PAGE_SZ;
        size_t rangeBitmapSizeBytes = (rangeNumPages + 7) / 8;
        totalRequiredSizeBytes += rangeBitmapSizeBytes;
    }

    totalRequiredSizeBytes = PAGE_RND_UP(totalRequiredSizeBytes);
    memMapEntry *pmaBitvecEntry = NULL;
    PhysicalMemoryAllocatorRange *pmaBitvecAllocationRange = NULL;
    for (size_t i = 0; i < mmu->usableMemoryRangeCount; i++)
    {
        if (mmu->usableMemoryRanges[i].size >= totalRequiredSizeBytes)
        {
            pmaBitvecEntry = &mmu->usableMemoryRanges[i];
            pmaBitvecAllocationRange = &s_physMemAllocator.allocationRanges[i];
            break;
        }
    }

    uint8_t *bitVecVirtAddrBasePtr = NULL; 
    // Special handling is required for the memory range we choose to house the
    // Free/Used bitvector
    {
        size_t pmaBitvecAllocationRangeSizeBytes = PAGE_RND_DWN(pmaBitvecEntry->size);
        size_t pmaBitvecAllocationRangeNumPages = pmaBitvecAllocationRangeSizeBytes / PAGE_SZ;
        size_t bitVecReservedNumBytes = PAGE_RND_UP(totalRequiredSizeBytes);
        size_t bitVecReservedNumPages = bitVecReservedNumBytes / PAGE_SZ;

        pmaBitvecAllocationRange->numAvailablePages = pmaBitvecAllocationRangeNumPages - bitVecReservedNumPages;
        pmaBitvecAllocationRange->startAddress = pmaBitvecEntry->offset + bitVecReservedNumBytes;
        pmaBitvecAllocationRange->endAddress = pmaBitvecEntry->offset + pmaBitvecAllocationRangeSizeBytes;
        
        uint8_t *bitVecVirtAddr = (uint8_t *)(pmaBitvecEntry->offset + mmu->hhdmOffset);
        FCL_memset(bitVecVirtAddr, 0, bitVecReservedNumBytes);
        bitVecVirtAddrBasePtr = bitVecVirtAddr;
    }

    uint8_t *bitVecVirtAddrIterator = bitVecVirtAddrBasePtr; 
    for (size_t i = 0; i < mmu->usableMemoryRangeCount; i++)
    {
        PhysicalMemoryAllocatorRange *pmaAllocationRange = &s_physMemAllocator.allocationRanges[i];
        if (pmaAllocationRange != pmaBitvecAllocationRange)
        {
            size_t numBytesInRange = PAGE_RND_DWN(mmu->usableMemoryRanges[i].size);
            pmaAllocationRange->startAddress = mmu->usableMemoryRanges[i].offset;
            pmaAllocationRange->endAddress = pmaAllocationRange->startAddress + numBytesInRange;
            pmaAllocationRange->numAvailablePages = numBytesInRange / PAGE_SZ;
        }
        pmaAllocationRange->pageAllocationsBitVec = bitVecVirtAddrIterator;
        pmaAllocationRange->pageAllocationsBitVecSize = (pmaAllocationRange->numAvailablePages + 7 / 8);
        bitVecVirtAddrIterator += pmaAllocationRange->pageAllocationsBitVecSize;

        // If the number of pages is not divisible by 8, we have extra pages in the allocator 
        // structure which do not exist in physical memory. Set these as allocated as well
        if (pmaAllocationRange->numAvailablePages % 8 != 0)
        {
            setBits(pmaAllocationRange->pageAllocationsBitVec,
                pmaAllocationRange->numAvailablePages,
                pmaAllocationRange->numAvailablePages % 8,
                true);
        }
    }


}

PAGE *pAllocFrame()
{
    uint32_t freePageBit = UINT32_MAX;
    PhysicalMemoryAllocatorRange *availablePmaRange = NULL;
    for (size_t i = 0; i < s_physMemAllocator.numAllocationRanges; i++)
    {
        PhysicalMemoryAllocatorRange *candidatePmaRange = &s_physMemAllocator.allocationRanges[i];
        if (candidatePmaRange->numAvailablePages == 0)
        {
            continue;
        }

        availablePmaRange = candidatePmaRange;
        availablePmaRange->numAvailablePages--;
        break;
    }
    if (availablePmaRange == NULL)
    {
        return NULL;
    }

    
    for (int i = 0; i < availablePmaRange->pageAllocationsBitVecSize; i++)
    {
        if (availablePmaRange->pageAllocationsBitVec[i] == UINT8_MAX)
        {
            continue;
        }
        uint8_t negatedByte = ~availablePmaRange->pageAllocationsBitVec[i];
        int bitPosition = 0;
        for (;; bitPosition++, negatedByte >>= 1)
        {
            if (negatedByte & 0x1)
            {
                break;
            }
        }
        freePageBit = i * 8 + bitPosition;
        break;
    }
    setBit(availablePmaRange->pageAllocationsBitVec, freePageBit, true);
    PAGE *page = (PAGE *)(availablePmaRange->startAddress + (freePageBit * PAGE_SZ));
    PAGE *virtPage = (PAGE *)(((uint8_t *)page) + getMMU()->hhdmOffset);

    FCL_memset(virtPage, 0, sizeof(PAGE));
    return page;
}

void pFreeFrame(PAGE *pPage)
{
    PAGE *pRoundedPage = (PAGE *)PAGE_RND_DWN(pPage);
    if (pRoundedPage != pPage)
    {
        printf("Page pointer is not aligned to a page boundary! Expected: %p, Given: %p\n", pRoundedPage, pPage);
    }
    uintptr_t address = (uintptr_t)pRoundedPage;

    PhysicalMemoryAllocatorRange *rangeToFree = NULL;
    for (size_t i = 0; i < s_physMemAllocator.numAllocationRanges; i++)
    {
        PhysicalMemoryAllocatorRange *candidatePmaRange = &s_physMemAllocator.allocationRanges[i];
        if (address < candidatePmaRange->startAddress)
        {
            continue;
        }
        rangeToFree = candidatePmaRange;
        break;
    }
    if (address > rangeToFree->endAddress)
    {
        printf("Trying to free address which does not fit in any usable range!\n");
    }

    size_t offsetInRange = (address - rangeToFree->startAddress);
    uint32_t pageNum = offsetInRange / PAGE_SZ;
    setBit(rangeToFree->pageAllocationsBitVec, pageNum, false);
    rangeToFree->numAvailablePages++;
}

TCStatus pFreeMemDescriptor(MemoryDescriptor *memdesc)
{
    CHECK_OR_RETURN_VAL(memdesc->virtualAddr != 0, STATUS_INVALID_ARG, "Memory descriptor has null virtual address\n");
    CHECK_OR_RETURN_VAL(memdesc->physicalAddr != 0, STATUS_INVALID_ARG, "Memory descriptor has null physical address\n");
    CHECK_OR_RETURN_VAL(memdesc->size != 0, STATUS_INVALID_ARG, "Memory descriptor has non 0 size\n");
    CHECK_OR_RETURN_VAL((memdesc->physicalAddr % PAGE_SZ) == 0, STATUS_INVALID_ARG, "Memory descriptor has non page-aligned physical address\n");

    size_t numRequiredPages = PAGE_RND_UP(memdesc->size) / PAGE_SZ;

    PAGE *pRoundedPage = (PAGE *)PAGE_RND_DWN(memdesc->physicalAddr);
    uintptr_t address = (uintptr_t)pRoundedPage;

    PhysicalMemoryAllocatorRange *rangeToFree = NULL;
    for (size_t i = 0; i < s_physMemAllocator.numAllocationRanges; i++)
    {
        PhysicalMemoryAllocatorRange *candidatePmaRange = &s_physMemAllocator.allocationRanges[i];
        if (address < candidatePmaRange->startAddress)
        {
            continue;
        }
        rangeToFree = candidatePmaRange;
        break;
    }
    CHECK_OR_RETURN_VAL(rangeToFree != NULL, STATUS_INVALID_ARG, "No matching physical memory range found for memory descriptor\n");
    CHECK_OR_RETURN_VAL(address + (numRequiredPages * PAGE_SZ) <= rangeToFree->endAddress, STATUS_INVALID_ARG, 
        "Memory descriptor does not fit in any physical memory range\n");

    size_t offsetInRange = (address - rangeToFree->startAddress);
    uint32_t pageNum = offsetInRange / PAGE_SZ;
    for (int i = 0; i < numRequiredPages; i++)
    {
        setBit(rangeToFree->pageAllocationsBitVec, pageNum + i, false);
    }
    rangeToFree->numAvailablePages += numRequiredPages;

    memdesc->virtualAddr = 0;
    memdesc->physicalAddr = 0;

    return STATUS_OK;
}

TCStatus pAllocMemDescriptor(MemoryDescriptor *memdesc)
{
    CHECK_OR_RETURN_VAL(memdesc->size > 0, STATUS_INVALID_ARG, "Cannot allocate a memory descriptor of size 0!\n");
    CHECK_OR_RETURN_VAL((memdesc->alignment % PAGE_SZ) == 0, STATUS_INVALID_ARG, "Cannot have alignment which is not a multiple of page size!\n");

    size_t numRequiredPages = PAGE_RND_UP(memdesc->size) / PAGE_SZ;
    size_t pageAlignment = memdesc->alignment / PAGE_SZ;

    uint32_t freeRangeStartBit = UINT32_MAX;
    PhysicalMemoryAllocatorRange *availablePmaRange = NULL;
    for (size_t i = 0; i < s_physMemAllocator.numAllocationRanges; i++)
    {
        PhysicalMemoryAllocatorRange *candidatePmaRange = &s_physMemAllocator.allocationRanges[i];
        if (candidatePmaRange->numAvailablePages < numRequiredPages)
        {
            continue;
        }

        availablePmaRange = candidatePmaRange;
        size_t numRemainingPages = candidatePmaRange->numAvailablePages;
        size_t numContiguousPages = 0;
        for (size_t j = 0; j < availablePmaRange->pageAllocationsBitVecSize; j++)
        {
            if (availablePmaRange->pageAllocationsBitVec[j] == UINT8_MAX)
            {
                numRemainingPages -= numContiguousPages;
                numContiguousPages = 0;
                if (numRemainingPages < numRequiredPages)
                    break;
                continue;
            }
            uint8_t negatedByte = ~availablePmaRange->pageAllocationsBitVec[j];
            for (int bitPosition = 0; bitPosition < 8; bitPosition++, negatedByte >>= 1)
            {
                if (   (numContiguousPages == 0)
                    && (negatedByte & 0x1)
                    && ((j * 8 + bitPosition) % pageAlignment))
                {
                    numRemainingPages--;
                    if (numRemainingPages < numRequiredPages)
                        break;
                }
                else if (negatedByte & 0x1)
                {
                    numContiguousPages++;
                    if (numContiguousPages == numRequiredPages)
                    {
                        freeRangeStartBit = (j * 8 + bitPosition) - numContiguousPages + 1;
                        goto loopExit;
                    }
                }
                else
                {
                    numRemainingPages -= numContiguousPages;
                    numContiguousPages = 0;
                    if (numRemainingPages < numRequiredPages)
                        break;
                }
            }
            if (numRemainingPages < numRequiredPages)
                break;
        }
    }
loopExit:
    CHECK_OR_RETURN_VAL(availablePmaRange != NULL, STATUS_BAD_ALLOC, "memory descriptor does not fit within any physical memory range\n");
    CHECK_OR_RETURN_VAL(freeRangeStartBit != UINT32_MAX, STATUS_BAD_ALLOC, "No inner memory range found which can fit the memory descriptor\n");

    availablePmaRange->numAvailablePages -= numRequiredPages;
    for (size_t i = 0; i < numRequiredPages; i++)
    {
        setBit(availablePmaRange->pageAllocationsBitVec, freeRangeStartBit + i, true);
    }

    memdesc->physicalAddr = availablePmaRange->startAddress + (freeRangeStartBit * PAGE_SZ);
    memdesc->virtualAddr = memdesc->physicalAddr + getMMU()->hhdmOffset;

    FCL_memset((uint8_t *)memdesc->virtualAddr, 0, PAGE_RND_UP(memdesc->size));

    return STATUS_OK;
}

static void *genericKernelMalloc(void *context, size_t size)
{
    return vmalloc(size);
}

static void genericKernelFree(void *context, void *ptr)
{
    vfree(ptr);
}

static void *genericKernelRealloc(void *context, void *ptr, size_t newSize)
{
    void *newPtr = vmalloc(newSize);
    VirtMemoryAllocation *header = (VirtMemoryAllocation *)(ptr - sizeof(VirtMemoryAllocation));
    FCL_memcpy(newPtr, ptr, header->size);
    vfree(ptr);
    return newPtr;
}

static FCL_Allocator s_genericKernelAllocator = (FCL_Allocator){
    .context = NULL,
    .FCL_allocator_malloc = genericKernelMalloc,
    .FCL_allocator_free = genericKernelFree,
    .FCL_allocator_realloc = genericKernelRealloc,
};


FCL_Allocator *getGenericKernelAllocator()
{
    return &s_genericKernelAllocator;
}