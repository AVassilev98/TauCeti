#include "kalloc.h"
#include "kerneldef.h"
#include "utils.h"
#include "stddef.h"
#include "string.h"
#include "stdbool.h"

#define USED_BLOCK_MAGIC_VAL 0xfedcba91

typedef struct PhysicalMemoryAllocator
{
    uint32_t numPages;
    uint8_t *pageAllocations;
} PhysicalMemoryAllocator;
static PhysicalMemoryAllocator s_physMemAllocator;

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

void initializePma()
{
    uint32_t numPages = ((uint64_t)&_memory_end - (uint64_t)&_memory_start) / PAGE_SZ;
    uint32_t bytesAllocated = (numPages + 7) / 8;
    uint32_t pagesAllocated = (bytesAllocated + PAGE_SZ - 1) / PAGE_SZ;
    uint8_t *kernelEndPage = (uint8_t *)PAGE_RND_UP(&_kernel_image_end);
    uint32_t numKernelPages = ((uint64_t)kernelEndPage - (uint64_t)&_memory_start) / PAGE_SZ;

    // Put the physical memory allocator buffer in the first page following the kernel image
    s_physMemAllocator.pageAllocations = kernelEndPage;
    printf("Kernel End Page: %p\n", kernelEndPage);
    s_physMemAllocator.numPages = numPages;
    // Clear the memory
    memset(s_physMemAllocator.pageAllocations, bytesAllocated, 0);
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
    return (PAGE *)(((uint64_t)&_memory_start) + freePageBit * PAGE_SZ);
}

void kfree_physical_frame(PAGE *pPage)
{
    PAGE *pRoundedPage = (PAGE *)PAGE_RND_DWN(pPage);
    if (pRoundedPage != pPage)
    {
        printf("Page pointer is not aligned to a page boundary! Expected: %p, Given: %p\n", pRoundedPage, pPage);
    }

    uint64_t memoryOffset = ((uint64_t)pPage) - ((uint64_t)&_memory_start);
    uint32_t pageNum = memoryOffset / PAGE_SZ;
    setBit(s_physMemAllocator.pageAllocations, pageNum, false);
}
