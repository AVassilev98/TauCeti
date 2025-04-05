#pragma once
#include "utils.h"
#include "FCL_allocator.h"
#include "kerneldef.h"
#include "stddef.h"
#include "mmu.h"

void initPhysicalMemoryAllocator();
PAGE *pAllocFrame();
void pFreeFrame(PAGE *);

void initAllocator();
void *vmalloc(size_t bytes);
void vfree(void *ptr);
FCL_Allocator *getGenericKernelAllocator();