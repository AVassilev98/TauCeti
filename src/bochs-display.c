
#include "bochs-display.h"
#include "mmu.h"
#include "pci.h"
#include "utils.h"
#include <stdint.h>
#include "printf.h"

#define BOCHS_DISPLAY_VENDOR_ID 0x1234
#define BOCHS_DISPLAY_DEVICE_ID 0x1111

#define BOCHS_VBE_INDEX_VERSION 0x500  // Offset to enable the display
#define BOCHS_VBE_INDEX_XRES   0x502  // Offset for X resolution register
#define BOCHS_VBE_INDEX_YRES   0x504  // Offset for Y resolution register
#define BOCHS_VBE_INDEX_BPP    0x506  // Offset for Bits Per Pixel register
#define BOCHS_VBE_INDEX_ENABLE 0x508  // Offset to enable the display
#define BOCHS_VBE_INDEX_BANK 0x50a  // Offset to enable the display

void bochs_write_register(void* bar0_base, uint32_t offset, uint16_t value) {
    *(volatile uint16_t*)(bar0_base + offset) = value;
}

uint16_t bochs_read_register(void* bar0_base, uint32_t offset) {
    uint16_t val =  *(volatile uint16_t*)(bar0_base + offset);
    return val;
}

static void bochsDisplayMapBar(BochsDisplay *display, PCIController *pciController, uint32_t barIdx)
{
    BarInfo *info = &display->device->barInfos[barIdx];
    CHECK_OR_RETURN(info->address == 0, "Bar %d is already mapped to %p\n", barIdx, info->address);
    CHECK_OR_RETURN(info->size != 0, "Bar %d has 0 size, no need to map\n", barIdx);

    PCIRegionSpace pciMemType;
    switch(info->memtype)
    {
        case BAR_MEM_TYPE_32:
            pciMemType = PCI_REGION_MEM_32;
            break;
        case BAR_MEM_TYPE_64:
            pciMemType = PCI_REGION_MEM_64;
            break;
    }

    void *addr = pciControllerAllocMemory(pciController, pciMemType, info->size, info->size);
    volatile uint32_t *bar = &display->device->pciConfig->bar0 + barIdx;

    info->address = (uint64_t)addr;
    info->virtualAddress = (uint64_t)mapDmaDevice((void *)info->address, info->size);
    uint32_t lowerHalfAddr = info->address & 0xFFFFFFFF;
    uint32_t upperHalfAddr = info->address >> 32;

    *bar = lowerHalfAddr;
    if (info->memtype == BAR_MEM_TYPE_64)
    {
        *(bar + 1) = upperHalfAddr;
    }

}

bool bochsDisplayTryCreate(BochsDisplay *display, PCIController *pciController)
{
    PCIDevice *device = pciControllerFindDevice(pciController, BOCHS_DISPLAY_VENDOR_ID, BOCHS_DISPLAY_DEVICE_ID);
    CHECK_OR_RETURN_VAL(device != NULL, false, "Could not find any bochs-display devices\n");

    display->xRes = 0;
    display->yRes = 0;
    display->bpp = 0;
    display->device = device;

    for (uint32_t i = 0; i < MAX_PCI_BAR_COUNT; i++)
    {
        bochsDisplayMapBar(display, pciController, i);
    }

    display->device->pciConfig->command |= 0x2;
    return true;
}


void bochsDisplayConfigure(BochsDisplay *bd, uint16_t xRes, uint16_t yRes, uint16_t bpp)
{

    uint64_t barConfigAddr = bd->device->barInfos[2].virtualAddress;
    bochs_read_register((void *)barConfigAddr, BOCHS_VBE_INDEX_VERSION);

    bochs_write_register((void *)barConfigAddr, BOCHS_VBE_INDEX_ENABLE, 0);

    bochs_write_register((void *)barConfigAddr, BOCHS_VBE_INDEX_XRES, xRes);
    bochs_write_register((void *)barConfigAddr, BOCHS_VBE_INDEX_YRES, yRes);
    bochs_write_register((void *)barConfigAddr, BOCHS_VBE_INDEX_BPP, bpp);
    bochs_read_register((void *)barConfigAddr, BOCHS_VBE_INDEX_XRES);
    bochs_read_register((void *)barConfigAddr, BOCHS_VBE_INDEX_YRES);
    bochs_read_register((void *)barConfigAddr, BOCHS_VBE_INDEX_BPP);
    bochs_write_register((void *)barConfigAddr, BOCHS_VBE_INDEX_ENABLE, 0x41);

}
void bochsDisplayPutPixel(BochsDisplay *bd, uint16_t x, uint16_t y, uint32_t color);
volatile void *bochsDisplayGetFramebuffer(BochsDisplay *bd)
{
    return (void *)bd->device->barInfos[0].virtualAddress;
}
