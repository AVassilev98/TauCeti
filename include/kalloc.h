#pragma once
#include "kerneldef.h"
#include "stddef.h"

// Allocates a page aligned to a page boundary
PAGE *kalloc_physical_frame();
void kfree_physical_frame(PAGE *);
void m_setup_pma();
void m_preparePmaForPaging();

void initAllocator();
void *vmalloc(size_t bytes);
void vfree(void *ptr);