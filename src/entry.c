#include "bochs-display.h"
#include "cpuinfo.h"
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
    FIELD_SET_V(stvec_val, SUPERVISOR_TRAP_VECTOR, _BASE, ((uint64_t)_trap) >> 2);
    SET_CSR_REG(SUPERVISOR_TRAP_VECTOR, stvec_val);
}

void setup_machine_exceptions()
{
    /* 
    * medeleg has a bit position allocated for every synchronous exception ... with
    * the index of the bit position equal to the value returned in the mcause register       
    */
    uint64_t medeleg_val = BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_U_ENVIRONMENT_CALL)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_S_ENVIRONMENT_CALL)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT)
                         | BIT_SET_64(SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT);

    uint64_t mideleg_val = BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_USER)
                         | BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_SUPERVISOR)
                         | BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_USER)
                         | BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_SUPERVISOR)
                         | BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_USER)
                         | BIT_SET_64(SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_SUPERVISOR);

    SET_CSR_REG(medeleg, medeleg_val);
    SET_CSR_REG(mideleg, mideleg_val);
}

void idle()
{
    printf("Entering idle loop\n");
    for(;;) {}
}

uint64_t deviceTreeAddr = 0;
DeviceTree deviceTree = {};
BochsDisplay bochs = {};

void enable_timer_interrupts(uint64_t timebase)
{
    // Enable timer interrupts
    uint64_t sie_value = 0;
    GET_CSR_REG(SUPERVISOR_INTERRUPT_ENABLE, sie_value);
    FIELD_SET_C(sie_value, SUPERVISOR_INTERRUPT_ENABLE, _SUPERVISOR_TIMER, _ENABLE);
    SET_CSR_REG(SUPERVISOR_INTERRUPT_ENABLE, sie_value);

    // Set our first timer interrupt
    uint64_t time = 0;
    GET_CSR_REG(TIME, time);
    time += timebase; // 1 second from now
    SET_CSR_REG(SUPERVISOR_TIME_COMPARE, time);

}

// Jump here from entry.S
 __attribute__((__aligned__(4))) void main()
{
    setup_supervisor_exceptions();
    asm volatile("add x1, x0, %0":: "r" ((uint64_t)&idle)); // Return Address (ra)

    const uint32_t xRes = 1920;
    const uint32_t yRes = 1080;
    initAllocator();

    printf("Device Tree Addr %p\n", _vaddr(deviceTreeAddr));
    deviceTreeParseBlob(&deviceTree, _vaddr(deviceTreeAddr));
    deviceTreePrint(&deviceTree);

    CPUInfo *cpuInfo = tryCreateCpuInfo(&deviceTree);
    enable_timer_interrupts(cpuInfo->timebase);

    PCIController controller;
    pciControllerConfigure(&controller, &deviceTree);
    bochsDisplayTryCreate(&bochs, &controller);
    bochsDisplayConfigure(&bochs, xRes, yRes, 0x20);

    volatile uint32_t *framebuffer = bochsDisplayGetFramebuffer(&bochs);

    const uint32_t colors[] = {0x00ff0000, 0x0000ff00, 0x000000ff, 0x00ffff00, 0x00ff00ff};
    uint32_t colorIdx = 0;
    while (true)
    {
        volatile uint32_t *framebufferTmp = framebuffer;
        uint32_t color = colors[colorIdx];
        colorIdx = (colorIdx + 1) % (sizeof(colors) / sizeof(*colors));
        for (uint32_t i = 0; i < xRes; i++)
        {
            for (uint32_t j = 0; j < yRes; j++)
            {
                *framebufferTmp = color;
                framebufferTmp++;
            }
        }
    }

    while (1)
    {
    }
}

static void m_setup_timer()
{
    uint64_t mcounteren_val = 0;
    FIELD_SET_C(mcounteren_val, MACHINE_COUNTER_ENABLE, _TIMER, _ALLOW);
    SET_CSR_REG(MACHINE_COUNTER_ENABLE, mcounteren_val);

    uint64_t menvcfg_val = 0;
    GET_CSR_REG(MACHINE_ENVIRONMENT_CONFIG, menvcfg_val);
    FIELD_SET_C(menvcfg_val, MACHINE_ENVIRONMENT_CONFIG, _STCE, _ENABLE);
    SET_CSR_REG(MACHINE_ENVIRONMENT_CONFIG, menvcfg_val);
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
        printf("DEBUG: %llx\n", val);
        FIELD_SET_C(val, MACHINE_STATUS, _MACHINE_PREVIOUS_PRIVILEGE, _SUPERVISOR);
        FIELD_SET_C(val, MACHINE_STATUS, _SUPERVISOR_INTERRUPTS_ENABLED, _YES);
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
        m_setup_timer();

        m_setup_pma();

        printf("%p\n", &main);
        m_enablePaging();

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