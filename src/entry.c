#include "bochs-display.h"
#include "kerneldef.h"
#include "stdint.h"
#include "utils.h"
#include "kalloc.h"
#include "regutils.h"
#include "riscv.h"
#include <stdbool.h>
#include "exceptions.h"  
#include "mmu.h"
#include "devicetree.h"
#include "pci.h"
#include "printf.h"

const volatile uint64_t smth = 3;
uint8_t kernelStacks[NUM_CORES][KERN_STACK_SZ];

void setup_supervisor_exceptions()
{
    uint64_t stvec_val = 0;
    FIELD_SET_C(stvec_val, SUPERVISOR_TRAP_VECTOR, _MODE, _DIRECT);
    FIELD_SET_V(stvec_val, SUPERVISOR_TRAP_VECTOR, _BASE, ((uint64_t)exception_handler) >> 2);
    SET_CSR_REG(SUPERVISOR_TRAP_VECTOR, stvec_val);
}

void setup_machine_exceptions()
{
    uint64_t stvec_val = 0;
    FIELD_SET_C(stvec_val, MACHINE_TRAP_VECTOR, _MODE, _DIRECT);
    FIELD_SET_V(stvec_val, MACHINE_TRAP_VECTOR, _BASE, ((uint64_t)exception_handler) >> 2);
    SET_CSR_REG(MACHINE_TRAP_VECTOR, stvec_val);
}

void idle()
{
    printf("Entering idle loop\n");
    for(;;) {}
}

uint64_t deviceTreeAddr = 0;
DeviceTree deviceTree = {};
BochsDisplay bochs = {};

// Jump here from entry.S
 __attribute__((__aligned__(4))) void main()
{
    asm volatile("add x1, x0, %0":: "r" ((uint64_t)&idle)); // Return Address (ra)

    const uint32_t xRes = 1920;
    const uint32_t yRes = 1080;

    printf("Device Tree Addr %p\n", deviceTreeAddr);
    deviceTreeParseBlob(&deviceTree, deviceTreeAddr);
    deviceTreePrint(&deviceTree);
    PCIController controller;
    pciControllerConfigure(&controller, &deviceTree);
    bochsDisplayTryCreate(&bochs, &controller);
    bochsDisplayConfigure(&bochs, xRes, yRes, 0x20);

    volatile uint32_t *framebuffer = bochsDisplayGetFramebuffer(&bochs);

    for (uint32_t i = 0; i < xRes; i++)
    {
        for (uint32_t j = 0; j < yRes; j++)
        {
            *framebuffer = 0x00ff0000;
            framebuffer++;
        }
    }

    while (1)
    {
    }
}

__attribute__((__aligned__(4))) void m_main() 
{ 
    asm volatile("add %0, x0, a1"
    : "=r" (deviceTreeAddr));

    unsigned hartId = getHartID();
    if (hartId == 0)
    {
        printf("text_start: %p\n", &_kern_virt_start);

        uint64_t val = 0;
        GET_CSR_REG(MACHINE_STATUS, val);
        FIELD_SET_C(val, MACHINE_STATUS, _MACHINE_PREVIOUS_PRIVILEGE, _SUPERVISOR);
        SET_CSR_REG(MACHINE_STATUS, val);

        uint64_t pmpcfg = 0;
        FIELD_SET_C(pmpcfg, PHYSICAL_MEMORY_PROTECTION_CONFIG, _READ, _YES);
        FIELD_SET_C(pmpcfg, PHYSICAL_MEMORY_PROTECTION_CONFIG, _WRITE, _YES);
        FIELD_SET_C(pmpcfg, PHYSICAL_MEMORY_PROTECTION_CONFIG, _EXECUTE, _YES);
        FIELD_SET_C(pmpcfg, PHYSICAL_MEMORY_PROTECTION_CONFIG, _ADDRESS_MATCH, _TOR);
        FIELD_SET_C(pmpcfg, PHYSICAL_MEMORY_PROTECTION_CONFIG, _LOCKED, _NO); 
        SET_CSR_REG(PHYSICAL_MEMORY_PROTECTION_CONFIG0, pmpcfg);

        uint64_t pmpaddr = 0;
        FIELD_SET_V(pmpaddr, PHYSICAL_MEMORY_PROTECTION_ADDRESS0, _ADDRESS, UINT64_MAX);
        SET_CSR_REG(PHYSICAL_MEMORY_PROTECTION_ADDRESS0, pmpaddr);

        // delegate all interrupts and exceptions to supervisor
        setup_machine_exceptions(); 


        setup_pma();

        SET_CSR_REG(medeleg, UINT64_MAX);
        SET_CSR_REG(mideleg, UINT64_MAX);

        printf("%p\n", &main);
        setup_supervisor_exceptions();

        // set registers to virtual
        // volatile uint64_t virt_offset = (uint64_t)&_memory_start;
        // volatile uint64_t supervisor_return_addr = (uint64_t)&idle + virt_offset;


        uint64_t satp_val = 0;
        setUpPageTable(&satp_val);
        PageTable *pgd = get_kernel_pagemap();
        mapKernel((uint64_t)&_kern_virt_start, pgd);

        // initialized = true;

        asm volatile("sfence.vma x0, x0");
        SET_CSR_REG(SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, satp_val);

        uint64_t higherHalfOffset = (uint64_t)&_kern_virt_start - (uint64_t)&_text_start;

        printf("Paging now enabled!\n");
        printf("Main Address: %p\n", &main);
        uint64_t ret_addr = (uint64_t)&main + higherHalfOffset;
        printf("Jumping to: %p\n", ret_addr);
        SET_CSR_REG(MACHINE_EXCEPTION_PROGRAM_COUNTER, ret_addr);

        printf("%p\n", ret_addr);

        // Adjust pointer registers
        asm volatile("add x2, x2, %0":: "r" (higherHalfOffset)); // Stack Pointer (sp)
        asm volatile("add x8, x8, %0":: "r" (higherHalfOffset)); // Frame Pointer (fp)

        // Reset other registers
        asm volatile("li x0, 0");       // Zero Register    (zero)
        asm volatile("li x1, 0");       // Return Address   (ra)
        asm volatile("li x3, 0");       // Global Pointer   (gp)
        asm volatile("li x4, 0");       // Thread Pointer   (tp)
        asm volatile("li x5, 0");       // Temp Register 0  (t0)
        asm volatile("li x6, 0");       // Temp Register 1  (t1)
        asm volatile("li x7, 0");       // Temp Register 2  (t2)
        asm volatile("li x9, 0");       // Save Register 1  (s1)
        asm volatile("li x10, 0");      // Arg Register 0   (a0)
        asm volatile("li x11, 0");      // Arg Register 1   (a1)
        asm volatile("li x12, 0");      // Arg Register 2   (a2)
        asm volatile("li x13, 0");      // Arg Register 3   (a3)
        asm volatile("li x14, 0");      // Arg Register 4   (a4)
        asm volatile("li x15, 0");      // Arg Register 5   (a5)
        asm volatile("li x16, 0");      // Arg Register 6   (a6)
        asm volatile("li x17, 0");      // Arg Register 7   (a7)
        asm volatile("li x18, 0");      // Save Register 2  (s2)
        asm volatile("li x19, 0");      // Save Register 3  (s3)
        asm volatile("li x20, 0");      // Save Register 4  (s4)
        asm volatile("li x21, 0");      // Save Register 5  (s5)
        asm volatile("li x22, 0");      // Save Register 6  (s6)
        asm volatile("li x23, 0");      // Save Register 7  (s7)
        asm volatile("li x24, 0");      // Save Register 8  (s8)
        asm volatile("li x25, 0");      // Save Register 9  (s9)
        asm volatile("li x26, 0");      // Save Register 10 (s10)
        asm volatile("li x27, 0");      // Save Register 11 (s11)
        asm volatile("li x28, 0");      // Temp Register 3  (t3)
        asm volatile("li x29, 0");      // Temp Register 4  (t4)
        asm volatile("li x30, 0");      // Temp Register 5  (t5)
        asm volatile("li x31, 0");      // Temp Register 6  (t6)

        asm volatile("sfence.vma x0, x0");
        asm volatile("mret");

    }
    else {
        while (true) {}
    }

}