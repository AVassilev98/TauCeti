#pragma once
#include "kerneldef.h"

// Allocates a page aligned to a page boundary
PAGE *kalloc_physical_frame();
void kfree_physical_frame(PAGE *);
void initializePma();