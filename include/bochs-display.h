#pragma once
#include "pci.h"

typedef struct BochsDisplay
{
    uint16_t xRes;
    uint16_t yRes;
    uint16_t bpp;
    PCIDevice *device;
} BochsDisplay;

bool bochsDisplayTryCreate(BochsDisplay *display, PCIController *pciController);
void bochsDisplayConfigure(BochsDisplay *bd, uint16_t xRes, uint16_t yRes, uint16_t bpp);
void bochsDisplayPutPixel(BochsDisplay *bd, uint16_t x, uint16_t y, uint32_t color);
volatile void *bochsDisplayGetFramebuffer(BochsDisplay *bd);
