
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

bool bochsDisplayTryCreate(BochsDisplay *display, PCIController *pciController)
{
    PCIDevice *device = NULL;
    size_t deviceCount = 0;

    TCStatus status = pciControllerFindDevice(pciController, BOCHS_DISPLAY_VENDOR_ID, BOCHS_DISPLAY_DEVICE_ID, NULL, &deviceCount);
    CHECK_OR_RETURN_VAL(status == STATUS_OK, false, "pciControllerFindDevice Failed\n");
    CHECK_OR_RETURN_VAL(deviceCount != 0, false, "No Bochs-display found!\n");
    CHECK_OR_RETURN_VAL(deviceCount == 1, false, "More than 1 device found! Does not support multiple displays\n");

    status = pciControllerFindDevice(pciController, BOCHS_DISPLAY_VENDOR_ID, BOCHS_DISPLAY_DEVICE_ID, &device, &deviceCount);
    CHECK_OR_RETURN_VAL(status == STATUS_OK, false, "pciControllerFindDevice Failed\n");
    CHECK_OR_RETURN_VAL(device != NULL, false, "Could not find any bochs-display devices\n");

    display->xRes = 0;
    display->yRes = 0;
    display->bpp = 0;
    display->device = device;

    for (uint32_t i = 0; i < MAX_PCI_BAR_COUNT; i++)
    {
        pciControllerDeviceMapBar(pciController, display->device, i);
    }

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
