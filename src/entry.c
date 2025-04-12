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
#include "limine.h"
#include "process.h"
#include "mmu.h"
#include "scheduler.h"
#include "virtio.h"

const volatile uint64_t smth = 3;
uint8_t kernelStacks[NUM_CORES][KERN_STACK_SZ];

__attribute__((used, section(".limine_requests")))
static volatile LIMINE_BASE_REVISION(3);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST,
    .revision = 0,
    .response = NULL
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_dtb_request dtb_request = {
    .id = LIMINE_DTB_REQUEST,
    .revision = 0,
    .response = NULL
};

__attribute__((used, section(".limine_requests_start")))
static volatile LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile LIMINE_REQUESTS_END_MARKER;

extern void user_save(void);
void setupSupervisorExceptions()
{
    uint64_t stvec_val = 0;
    FIELD_SET_C(stvec_val, SUPERVISOR_TRAP_VECTOR, _MODE, _DIRECT);
    FIELD_SET_V(stvec_val, SUPERVISOR_TRAP_VECTOR, _BASE, ((uint64_t)user_save) >> 2);
    SET_CSR_REG(SUPERVISOR_TRAP_VECTOR, stvec_val);    
}

void idle()
{
    printf("Entering idle loop\n");
    for(;;) {}
}

DeviceTree deviceTree = {};
BochsDisplay bochs = {};

void setupTimerInterrupts(uint64_t timebase)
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

void enableInterrupts()
{
    uint64_t supervisorStatus = 0;
    GET_CSR_REG(SUPERVISOR_STATUS, supervisorStatus);
    FIELD_SET_C(supervisorStatus, SUPERVISOR_STATUS, _SUPERVISOR_INTERRUPTS_ENABLED, _YES);
    SET_CSR_REG(SUPERVISOR_STATUS, supervisorStatus);
}

void disableInterrupts()
{
    uint64_t supervisorStatus = 0;
    GET_CSR_REG(SUPERVISOR_STATUS, supervisorStatus);
    FIELD_SET_C(supervisorStatus, SUPERVISOR_STATUS, _SUPERVISOR_INTERRUPTS_ENABLED, _NO);
    SET_CSR_REG(SUPERVISOR_STATUS, supervisorStatus);
}

void initkernelProcess(ProcessInfo *kernelProcess)
{
    kernelProcess->pid = 0;
}

// Jump here from entry.S
 __attribute__((__aligned__(4))) void main()
{
    printf("Entering TauCeti OS Supervisor Mode\n");
    setupSupervisorExceptions();
    initializeMMU();
    initPhysicalMemoryAllocator();
    initAllocator(); 

    uint32_t xRes = 0;
    uint32_t yRes = 0;

    volatile uint32_t *framebuffer = NULL;
    uint64_t deviceTreeAddr = (uint64_t)dtb_request.response->dtb_ptr;
    printf("Device Tree Addr %p\n", deviceTreeAddr);
    deviceTreeParseBlob(&deviceTree, deviceTreeAddr);
    deviceTreePrint(&deviceTree);

    CPUInfo *cpuInfo = tryCreateCpuInfo(&deviceTree);
    setupTimerInterrupts(cpuInfo->timebase);

    pciControllerInitialize(pciControllerGet(), &deviceTree);

    BochsDisplay display = {};
    bochsDisplayTryCreate(&display, pciControllerGet());
    xRes = 2560;//framebuffer_request.response->framebuffers[0]->width;
    yRes = 1600;//framebuffer_request.response->framebuffers[0]->height;
    bochsDisplayConfigure(&display, 
        xRes,
        yRes,
        32);

    framebuffer = (volatile uint32_t *)bochsDisplayGetFramebuffer(&display);

    VirtIODeviceList deviceList = {};
    initializeVirtIODevices(&deviceList, pciControllerGet());

    // ProcessInfo kernelProcess = {};
    // initkernelProcess(&kernelProcess);

    // enableInterrupts();
    // ProcessMemRangeInfo processMemoryRanges1 = {};
    // ProcessMemRangeInfo processMemoryRanges2 = {};
    // ProcessInfo *p1 = createProcess(&processMemoryRanges1);
    // ProcessInfo *p2 = createProcess(&processMemoryRanges2);

    // initScheduler();
    // schedulerAddProcess(p1);
    // schedulerAddProcess(p2);
    // schedule();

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