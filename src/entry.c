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
    }
    while (1) {}
} 