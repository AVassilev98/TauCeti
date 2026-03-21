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
#include "block-device.h"
#include "vfs.h"
#include "devfs.h"
#include "syscall.h"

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
    time += timebase * 5; // 1 second from now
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
 __attribute__((__aligned__(4))) TCStatus main()
{
    printf("Entering TauCeti OS Supervisor Mode\n");
    setupSupervisorExceptions();
    initializeMMU();
    initPhysicalMemoryAllocator();
    initAllocator();

    uint32_t xRes = 0;
    uint32_t yRes = 0;

    uint64_t deviceTreeAddr = (uint64_t)dtb_request.response->dtb_ptr;
    printf("Device Tree Addr %p\n", deviceTreeAddr);
    deviceTreeParseBlob(&deviceTree, deviceTreeAddr);
    deviceTreePrint(&deviceTree);

    CPUInfo *cpuInfo = tryCreateCpuInfo(&deviceTree);
    setupTimerInterrupts(cpuInfo->timebase);

    pciControllerInitialize(pciControllerGet(), &deviceTree);

    xRes = framebuffer_request.response->framebuffers[0]->width;
    yRes = framebuffer_request.response->framebuffers[0]->height;
    CHECK_OK_OR_RETURN(initializeVFSContext(getGenericKernelAllocator()), "Failed to init VFS context\n");

    virtIODeviceGroupInitialize();
    virtIOKeyboardDeviceInit();
    blockDeviceGroupInitialize();

    // Mount discovered ext2 filesystems with the VFS (target "/")
    BlockDeviceGroup *bdGroup = getBlockDeviceGroup();
    for (size_t i = 0; i < bdGroup->numDevices; i++) {
        if (bdGroup->mounted[i] && bdGroup->superblocks[i]) {
            VFSSuperBlock *sb = bdGroup->superblocks[i];
            if (sb->rootDentry) {
                VFSContext *ctx = getVFSContext();
                FCL_VFSMountpoint_DListNode *mntNode = FCL_VFSMountpoint_dlist_node_make(&ctx->mountPointList);
                if (mntNode) {
                    mntNode->data = (VFSMountpoint){ .rootDentry = sb->rootDentry, .sb = sb };
                    const char rootTarget[] = "/";
                    FCL_memcpy(mntNode->data.target, rootTarget, sizeof(rootTarget));
                    FCL_VFSMountpoint_dlist_append_node(&ctx->mountPointList, mntNode);
                    printf("Registered ext2 mount for block device %zu\n", i);
                }
            }
        }
    }

    // Mount devfs at /dev and register hardware devices
    {
        VFSSuperBlock *devSB = mountDevFS();
        if (devSB) {
            VFSContext *ctx = getVFSContext();
            FCL_VFSMountpoint_DListNode *mntNode = FCL_VFSMountpoint_dlist_node_make(&ctx->mountPointList);
            if (mntNode) {
                mntNode->data = (VFSMountpoint){ .rootDentry = devSB->rootDentry, .sb = devSB };
                const char devTarget[] = "/dev";
                FCL_memcpy(mntNode->data.target, devTarget, sizeof(devTarget));
                FCL_VFSMountpoint_dlist_append_node(&ctx->mountPointList, mntNode);
                printf("Registered devfs mount at /dev\n");
            }

            // /dev/fb0
            {
                struct limine_framebuffer *fb = framebuffer_request.response->framebuffers[0];
                size_t fbSize = fb->pitch * yRes;
                uintptr_t fbPhysAddr = (uintptr_t)paddr(fb->address);
                devfsRegisterFramebuffer(fbPhysAddr, fbSize, xRes, yRes, fb->pitch, fb->bpp);
            }

            // /dev/kbd
            devfsRegisterKeyboard();
        }
    }

    initScheduler();

    ProcessInfo proc = {};
    tryCreateProcessFromELF("/doom", &proc);
    schedulerAddProcess(&proc);
    schedule();
    ASSERT(false, STATUS_INVALID_STATE);
    return -1;
}