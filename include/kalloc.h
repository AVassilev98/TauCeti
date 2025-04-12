#pragma once
#include "utils.h"
#include "FCL_allocator.h"
#include "kerneldef.h"
#include "stddef.h"
#include "mmu.h"

typedef struct MemoryDescriptor
{
    size_t size;
    size_t alignment;
    uintptr_t physicalAddr;
    uintptr_t virtualAddr;
} MemoryDescriptor;

TCStatus pAllocMemDescriptor(MemoryDescriptor *memdesc);
TCStatus pFreeMemDescriptor(MemoryDescriptor *memdesc);

void initPhysicalMemoryAllocator();
PAGE *pAllocFrame();
void pFreeFrame(PAGE *);

void initAllocator();
void *vmalloc(size_t bytes);
void vfree(void *ptr);
FCL_Allocator *getGenericKernelAllocator();