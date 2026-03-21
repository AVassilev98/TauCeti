#pragma once
#include "kerneldef.h"
#include "riscv.h"
#include "utils.h"
#include "limine.h"

typedef struct PAGE
{
    uint8_t data[PAGE_SZ];
} PAGE;

typedef struct PageSettings
{
    bool read;
    bool write;
    bool execute;
    bool user;
    bool global;
} PageSettings;

typedef struct PageAttributes
{
    bool read;
    bool write;
    bool execute;
    bool user;
    bool global;
    bool accessed;
    bool dirty;
} PageAttributes;

typedef struct PageTable
{
    PAGE_TABLE_ENTRY_SV48   ptes[1 << 9];
} PageTable;

typedef struct  {
    uint64_t offset;
    uint64_t size;
} memMapEntry;

#define MAX_USABLE_MEMORY_ENTRIES 256
typedef struct 
{
    struct limine_memmap_entry **bootTimeMemoryMaps;
    uint64_t numBootTimeEntries;
    memMapEntry usableMemoryRanges[MAX_USABLE_MEMORY_ENTRIES];
    memMapEntry kernelPhysicalMemoryRange;
    memMapEntry kernelVirtualMemoryRange;
    uint64_t usableMemoryRangeCount;

    uint64_t hhdmOffset;
    PageTable *kPageTableVirt;
} MMU;
void initializeMMU();
MMU *getMMU();

VIRTUAL_ADDRESS_SV48 mapPhysToUser(PHYSICAL_ADDRESS_SV48 phys_addr, size_t numBytes, PageSettings pageSettings, PageTable *page_table);
VIRTUAL_ADDRESS_SV48 mapAnyToUser(size_t numBytes, PageSettings pageSettings, PageTable *page_table);
TCStatus pagesMapToAnyPagingOff(VIRTUAL_ADDRESS_SV48 virt_addr, size_t numBytes, PageSettings pageAttributes, PageTable *page_table);
TCStatus pagesMapToAddrPagingOff(VIRTUAL_ADDRESS_SV48 virt_addr, size_t numBytes, PHYSICAL_ADDRESS_SV48 phys_addr, PageSettings pageAttributes, PageTable *page_table);
PageTable *getKernelPageTable();
TCStatus mapKernelIntoPageTable(PageTable *pageTable);
TCStatus swapPageTable(PageTable *newPageTable);
inline static void *vaddr(void *paddr) { return (void *)((uintptr_t)paddr + getMMU()->hhdmOffset); };
inline static void *paddr(void *vaddr) { return (void *)((uintptr_t)vaddr - getMMU()->hhdmOffset); };

void dumpPageTable(MMU *mmu, PageTable *pageTable);
void dumpPage(PAGE *physPage);
void enablePaging();
void *mapDmaDevice(volatile void *phys_addr, size_t bytes);
