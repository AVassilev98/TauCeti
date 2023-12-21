#pragma once
#include "stdint.h"
#include "kerneldef.h"

#define PAGE_RND_UP(addr) ((((uint64_t)addr + PAGE_SZ - 1) / PAGE_SZ) * PAGE_SZ) 
#define PAGE_RND_DWN(addr) ((((uint64_t)addr) / PAGE_SZ) * PAGE_SZ)

uint8_t getHartID();
void print(char *line);
void printf(char *line, ...);
void printMemLayout();