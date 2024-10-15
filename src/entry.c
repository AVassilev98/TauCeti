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
#include "vga.h"
#include "pci.h"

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

// Jump here from entry.S
 __attribute__((__aligned__(4))) void main()
{
    unsigned hartId = UINT32_MAX;
    uint64_t deviceTreeAddr = 0;
    asm volatile("add %0, x0, a1"
    : "=r" (deviceTreeAddr));

    asm volatile("add %0, x0, tp"
        : "=r" (hartId));
    volatile int i = 2;
    volatile int b = 3;
    i += b;

    if(hartId == 0)
    {
        printf("Device Tree Addr %x\n");
        printf("Wazzap\n"); 

        // printf("Hello from Hart %u\n", hartId);
        // printMemLayout();
        // PAGE *pageList[0x60] = {};
        // for (int i = 0x0; i < 0x60; i++)
        // {
        //     pageList[i] = kalloc_physical_frame();
        //     printf("Allocated page at %p\n", pageList[i]);
        // }
        // for (int i = 0x10; i < 0x30; i++)
        // {
        //     kfree_physical_frame(pageList[i]);
        //     printf("Freed page at %p\n", pageList[i]);   
        // }
        // for (int i = 0x10; i < 0x30; i++)
        // {
        //     pageList[i] = kalloc_physical_frame();
        //     printf("Allocated page at %p\n", pageList[i]);   
        // }
    }
    while (1) {}
}

typedef struct PciHeader {
    uint16_t vendorID;
    uint16_t deviceID;
    uint16_t command;
    uint8_t revID;
    uint8_t progIF;
    uint8_t subclass;
    uint8_t classCode;
    uint8_t cacheLineSize;
    uint8_t latencyTimer;
    uint8_t headerType;
    uint8_t bist;
    uint32_t bar0;
    uint32_t bar1;
    uint32_t bar2;
    uint32_t bar3;
    uint32_t bar4;
    uint32_t bar5;
    uint32_t cardbusCisPtr;
    uint16_t subsystemVendorID;
    uint16_t subsystermID;
} PciHeader;

void read_bar_value(volatile uint32_t *barAddr)
{
    volatile uint32_t originalValue = *barAddr;
    *barAddr = 0xFFFFFFFF;
    volatile uint32_t newValue = *barAddr;
    uint32_t decodedValue = 1 + ~(newValue ^ originalValue);

    printf("Original value: %x, new value: %x, decoded value: %x\n", originalValue, newValue, decodedValue);
    *barAddr = originalValue;
}

#define PCI_CONTROLLER_BASE 0x30000000
void vgaSetConfig(uint32_t bus, uint32_t device, uint32_t function, uint32_t offset, uint32_t value)
{
    uint64_t address = PCI_CONTROLLER_BASE + (((bus * 256) + (device * 8) + function) * 4096) + offset;
    volatile PciHeader *val = (volatile PciHeader*)address;


    read_bar_value(&val->bar0);
    read_bar_value(&val->bar2);
    val->bar0 = value + 0x10000000;
    val->bar2 = value;
    val->command |= 0x2;

    printf("vendorId: %x, deviceId: %x\n", val->vendorID, val->deviceID);
    printf("cachelineSize: %x", val->cacheLineSize);
    printf("latency timer: %x\n", val->latencyTimer);
    printf("command: %x\n", val->command);
    printf("header type: %x\n", val->headerType);
    printf("bar[0]: %x\n", val->bar0);
    printf("bar[1]: %x\n", val->bar1);
    printf("bar[2]: %x\n", val->bar2);
    printf("bar[3]: %x\n", val->bar3);
    printf("bar[4]: %x\n", val->bar4);
    printf("bar[5]: %x\n", val->bar5);
}

#define BOCHS_VBE_INDEX_VERSION 0x500  // Offset to enable the display
#define BOCHS_VBE_INDEX_XRES   0x502  // Offset for X resolution register
#define BOCHS_VBE_INDEX_YRES   0x504  // Offset for Y resolution register
#define BOCHS_VBE_INDEX_BPP    0x506  // Offset for Bits Per Pixel register
#define BOCHS_VBE_INDEX_ENABLE 0x508  // Offset to enable the display
#define BOCHS_VBE_INDEX_BANK 0x50a  // Offset to enable the display
void bochs_write_register(void* bar0_base, uint32_t offset, uint16_t value) {
    *(volatile uint16_t*)(bar0_base + offset) = value;
}

void bochs_read_register(void* bar0_base, uint32_t offset) {
    uint32_t val = *(volatile uint16_t*)(bar0_base + offset);
    printf("Read value: %x\n", val);
}

// Example to set resolution and enable the display
void init_bochs_display(void* bar0_base) {
    bochs_read_register(bar0_base, BOCHS_VBE_INDEX_VERSION);  // Set X resolution

    bochs_write_register(bar0_base, BOCHS_VBE_INDEX_ENABLE, 0);   // Enable the display


    bochs_write_register(bar0_base, BOCHS_VBE_INDEX_XRES, 1024);  // Set X resolution
    bochs_write_register(bar0_base, BOCHS_VBE_INDEX_YRES, 768);   // Set Y resolution
    bochs_write_register(bar0_base, BOCHS_VBE_INDEX_BPP, 32);     // Set 32-bit color depth
    bochs_read_register(bar0_base, BOCHS_VBE_INDEX_XRES);  // Set X resolution
    bochs_read_register(bar0_base, BOCHS_VBE_INDEX_YRES);  // Set X resolution
    bochs_read_register(bar0_base, BOCHS_VBE_INDEX_BPP);  // Set X resolution
    bochs_write_register(bar0_base, BOCHS_VBE_INDEX_ENABLE, 0x41);   // Enable the display

}

DeviceTree deviceTree = {};

__attribute__((__aligned__(4))) void m_main() 
{ 
    uint64_t m_main_addr;
    uint64_t deviceTreeAddr = 0;

    asm volatile("add %0, x0, a1"
    : "=r" (deviceTreeAddr));
    asm volatile("add %0, x0, t3"
    : "=r" (m_main_addr));
    printf("Hello\n");


    vgaSetConfig(0, 1, 0, 0, 0x40000000);
    printf("Base bar0 val %x\n", *((uint32_t *)0x50000000));
    uint32_t *bar0Addr = (uint32_t *)(0x50000000);
    init_bochs_display((void *)(0x40000000));

    uint32_t *tmp = bar0Addr;
    for (uint32_t i = 0; i < 0x400; i++)
    {
        for (uint32_t j = 0; j < 0x300; j++)
        {
            *tmp = 0x00ff0000;
            tmp++;
        }
    }
    // printWord(bar0Addr);
    printf("Base bar0 val %x\n", *((uint32_t *)0x50000000));

    unsigned hartId = getHartID();

    if (hartId == 0)
    {
        printf("Device Tree Addr %p\n", deviceTreeAddr);
        deviceTreeParseBlob(&deviceTree, deviceTreeAddr);
        deviceTreePrint(&deviceTree);
        PCIController controller;
        pciControllerConfigure(&controller, &deviceTree);

        printf("M_MAIN: %p\n", m_main_addr); 
        printf("kernel_stacks: %p\n", kernelStacks);
        return;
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

        // SET_CSR_REG(medeleg, UINT64_MAX);
        // SET_CSR_REG(mideleg, UINT64_MAX);

        // printf("%p\n", &main);
        // setup_supervisor_exceptions();

        //set registers to virtual
        // volatile uint64_t virt_offset = KERNEL_VIRT_BASE_OFFSET - (uint64_t)&_memory_start;
        // volatile uint64_t supervisor_return_addr = (uint64_t)&idle + virt_offset;


        uint64_t satp_val = 0;
        // setup_mmu(&satp_val);

        // initialized = true;

        asm volatile("sfence.vma x0, x0");
        SET_CSR_REG(SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION, satp_val);

        printf("Paging now enabled!\n");
        printf("%p\n", &main);
        uint64_t ret_addr = (uint64_t)&main + KERNEL_VIRT_BASE_OFFSET;
        SET_CSR_REG(MACHINE_EXCEPTION_PROGRAM_COUNTER, ret_addr);

        printf("%p\n", ret_addr);

        static const uint64_t offset = KERNEL_VIRT_BASE_OFFSET;
        asm volatile("add sp, sp, %0"
        :                                       
        : "r"(offset));
        asm volatile("add fp, fp, %0"
        :                                       
        : "r"(offset));


        asm volatile("li x1, 0");
        asm volatile("li x3, 0");
        asm volatile("li x4, 0");
        asm volatile("li x5, 0");
        asm volatile("li x6, 0");
        asm volatile("li x7, 0");
        asm volatile("li x9, 0");
        asm volatile("li x13, 0");
        asm volatile("li x14, 0");
        asm volatile("li x15, 0");
        asm volatile("li x16, 0");
        asm volatile("li x17, 0");
        asm volatile("li x18, 0");
        asm volatile("li x19, 0");
        asm volatile("li x20, 0");
        asm volatile("li x21, 0");
        asm volatile("li x22, 0");
        asm volatile("li x23, 0");
        asm volatile("li x24, 0");
        asm volatile("li x25, 0");
        asm volatile("li x26, 0");
        asm volatile("li x27, 0");
        asm volatile("li x28, 0");
        asm volatile("li x29, 0");
        asm volatile("li x30, 0");
        asm volatile("li x31, 0");


        asm volatile("sfence.vma x0, x0");
        asm volatile("mret");

    }
    else {
        while (true) {}
    }

}