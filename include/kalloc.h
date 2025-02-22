#pragma once
#include "kerneldef.h"
#include "stddef.h"

void initPhysicalMemoryAllocator();
PAGE *pAllocFrame();
void pFreeFrame(PAGE *);

void initAllocator();
void *vmalloc(size_t bytes);
void vfree(void *ptr);