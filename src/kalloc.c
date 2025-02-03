#include "kalloc.h"
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"
#include "stddef.h"
#include "string.h"
#include "stdbool.h"
#include "printf.h"
#include "regutils.h"
#include "mmu.h"

#define USED_BLOCK_MAGIC_VAL 0xfedcba91

typedef struct PhysicalMemoryAllocator
{
    uint32_t numPages;
    uint8_t *pageAllocations;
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
        PAGE_TABLE_ENTRY_SV39 pte = 0;
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _VALID, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _READ, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _WRITE, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _EXECUTE, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _GLOBAL, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _USER, _NO);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _ACCESSED, _YES);
        FIELD_SET_C(pte, PAGE_TABLE_ENTRY_SV39, _DIRTY, _YES);

        pagesMapToAnyPagingOff(freeTailSentinel.startAddr, PAGE_RND_UP(allocationSize), pte, get_kernel_pagemap());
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

    printf("Allocated %llu bytes\n", bytes);
    dump_list(&freeHeadSentinel, &freeTailSentinel);
    dump_list(&usedHeadSentinel, &usedTailSentinel);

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

    printf("freed %p\n", ptr);
    dump_list(&freeHeadSentinel, &freeTailSentinel);
    dump_list(&usedHeadSentinel, &usedTailSentinel);

}

void initAllocator()
{
    uint8_t *kernelEndPage = (uint8_t *)PAGE_RND_UP(&_kernel_image_end);
    uint32_t freeMemoryBytes = ((size_t)kernelEndPage - (size_t)&_memory_start);
    freeHeadSentinel.prev = NULL;
    freeHeadSentinel.next = &freeTailSentinel;
    freeHeadSentinel.size = 0;
    freeTailSentinel.prev = &freeHeadSentinel;
    freeTailSentinel.startAddr = VIRT_ALLOC_MEM_START;
    freeTailSentinel.size = min(freeMemoryBytes, VIRT_ALLOC_MEM_END - VIRT_ALLOC_MEM_START);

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

void m_setup_pma()
{
    uint32_t numPages = ((uint64_t)&_memory_end - (uint64_t)&_memory_start) / PAGE_SZ;
    uint32_t bytesAllocated = (numPages + 7) / 8;
    uint32_t pagesAllocated = (bytesAllocated + PAGE_SZ - 1) / PAGE_SZ;
    uint8_t *kernelEndPage = (uint8_t *)PAGE_RND_UP(&_kernel_image_end);
    uint32_t freeMemoryBytes = ((size_t)kernelEndPage - (size_t)&_memory_start);
    uint32_t numKernelPages = freeMemoryBytes / PAGE_SZ;

    // Put the physical memory allocator buffer in the first page following the kernel image
    s_physMemAllocator.pageAllocations = kernelEndPage;
    printf("Kernel End Page: %p\n", kernelEndPage);
    s_physMemAllocator.numPages = numPages;
    // Clear the memory
    memset(s_physMemAllocator.pageAllocations, 0, bytesAllocated);
    // Set the initial N bits in allocator (kernel image pages + allocator pages) to 
    // indicate that these pages are allocated
    setBits(s_physMemAllocator.pageAllocations, 0, numKernelPages + pagesAllocated, true);
    // If the number of pages is not divisible by 8, we have extra pages in the allocator 
    // structure which do not exist in physical memory. Set these as allocated as well
    if (numPages % 8 != 0)
    {
        uint32_t excessBits = (bytesAllocated * 8) - numPages;
        setBits(s_physMemAllocator.pageAllocations, numPages, excessBits, true);
    }
}

PAGE *kalloc_physical_frame()
{
    uint32_t freePageBit = UINT32_MAX;
    uint32_t numBytes = (s_physMemAllocator.numPages + 7) / 8;
    for (int i = 0; i < numBytes; i += 1)
    {
        if (s_physMemAllocator.pageAllocations[i] == 0xff)
        {
            continue;
        }
        uint32_t negatedByte = ~s_physMemAllocator.pageAllocations[i];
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
    if (freePageBit == UINT32_MAX)
    {
        return NULL;
    }
    setBit(s_physMemAllocator.pageAllocations, freePageBit, true);
    return (PAGE *)((size_t)PHYS_MEM_START + freePageBit * PAGE_SZ);
}

void kfree_physical_frame(PAGE *pPage)
{
    PAGE *pRoundedPage = (PAGE *)PAGE_RND_DWN(pPage);
    if (pRoundedPage != pPage)
    {
        printf("Page pointer is not aligned to a page boundary! Expected: %p, Given: %p\n", pRoundedPage, pPage);
    }

    uint64_t memoryOffset = ((size_t)pPage - (size_t)PHYS_MEM_START);
    uint32_t pageNum = memoryOffset / PAGE_SZ;
    setBit(s_physMemAllocator.pageAllocations, pageNum, false);
}

void m_preparePmaForPaging()
{
    printf("DEBUG: Original: %p, new: %p, %p physmemstart \n", 
    s_physMemAllocator.pageAllocations, _vaddr(s_physMemAllocator.pageAllocations), &_memory_start);
    s_physMemAllocator.pageAllocations = _vaddr(s_physMemAllocator.pageAllocations);
}