#include "kerneldef.h"
#include "stdint.h"
#include "utils.h"
#include "kalloc.h"

const volatile uint64_t smth = 3;
uint8_t kernelStacks[NUM_CORES][KERN_STACK_SZ];

// Jump here from entry.S
void main()
{
    unsigned hartId = getHartID();
    if(hartId == 0)
    {
        printf("Hello from Hart %u\n", hartId);
        printMemLayout();
        initializePma();
        PAGE *pageList[0x60] = {};
        for (int i = 0x0; i < 0x60; i++)
        {
            pageList[i] = kalloc_physical_frame();
            printf("Allocated page at %p\n", pageList[i]);
        }
        for (int i = 0x10; i < 0x30; i++)
        {
            kfree_physical_frame(pageList[i]);
            printf("Freed page at %p\n", pageList[i]);   
        }
        for (int i = 0x10; i < 0x30; i++)
        {
            pageList[i] = kalloc_physical_frame();
            printf("Allocated page at %p\n", pageList[i]);   
        }
    }
    while (1) {}
} 