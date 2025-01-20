#pragma once

#include "devicetree.h"
#include "stdbool.h"

#define PCI_REGION_ADDR_CONFIG
#define PCI_REGION_ADDR_CONFIG_REGISTER_NUMBER                      7:0
#define PCI_REGION_ADDR_CONFIG_FUNCTION_NUMBER                      10:8
#define PCI_REGION_ADDR_CONFIG_DEVICE_NUMBER                        15:11
#define PCI_REGION_ADDR_CONFIG_BUS_NUMBER                           23:16
#define PCI_REGION_ADDR_CONFIG_SPACE                                25:24
#define PCI_REGION_ADDR_CONFIG_SPACE_CONFIGURATION                  0x0
#define PCI_REGION_ADDR_CONFIG_SPACE_IO                             0x1
#define PCI_REGION_ADDR_CONFIG_SPACE_MEM_32                         0x2
#define PCI_REGION_ADDR_CONFIG_SPACE_MEM_64                         0x3
#define PCI_REGION_ADDR_CONFIG_RESERVED                             28:26
#define PCI_REGION_ADDR_CONFIG_ALIASED                              29:29
#define PCI_REGION_ADDR_CONFIG_PREFETCHABLE                         30:30
#define PCI_REGION_ADDR_CONFIG_RELOCATABLE                          31:31

typedef enum PCIRegionSpace
{
    PCI_REGION_CONFIG = PCI_REGION_ADDR_CONFIG_SPACE_CONFIGURATION,
    PCI_REGION_IO = PCI_REGION_ADDR_CONFIG_SPACE_IO,
    PCI_REGION_MEM_32 = PCI_REGION_ADDR_CONFIG_SPACE_MEM_32,
    PCI_REGION_MEM_64 = PCI_REGION_ADDR_CONFIG_SPACE_MEM_64,
} PCIRegionSpace;

typedef struct PCIConfig {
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
} PCIConfig;

typedef struct PCIRegionConfig
{
    bool relocatable;
    bool prefetchable;
    bool aliased;
    PCIRegionSpace spaceCode;
    uint32_t busId;
    uint32_t deviceId;
    uint32_t functionId;
    uint32_t regNum;

    uint64_t pciAddress;
    uint64_t cpuAddress;
    uint64_t size;

    uint64_t used;
} PCIRegionConfig;

#define MAX_PCI_BAR_COUNT 6
typedef enum BarMemoryType
{
    BAR_MEM_TYPE_32,
    BAR_MEM_TYPE_64,
} BarMemoryType;

typedef struct BarInfo
{
    uint64_t virtualAddress;
    uint64_t address;
    uint64_t size;
    BarMemoryType memtype;
    bool prefetchable;
} BarInfo;

typedef struct PCIDevice
{
    uint32_t bus;
    uint32_t device;
    uint32_t function;
    BarInfo barInfos[MAX_PCI_BAR_COUNT];
    volatile PCIConfig *pciConfig;
} PCIDevice;

#define MAX_PCI_REGIONS 16
#define MAX_PCI_DEVICES 256
typedef struct PCIController
{
    uint64_t baseAddress;
    uint64_t regBase;
    uint64_t regSize;

    bool dmaCoherent;
    uint32_t regionCount;
    PCIRegionConfig pciRegions[MAX_PCI_REGIONS];
    uint32_t deviceCount;
    PCIDevice pciDevices[MAX_PCI_REGIONS];
} PCIController;

void pciControllerConfigure(PCIController *pciController, DeviceTree *deviceTree);
volatile PCIConfig *pciControllerGetDeviceHeader(PCIController *pciController, uint32_t bus, uint32_t device, uint32_t function);
PCIDevice *pciControllerFindDevice(PCIController *pciController, uint32_t vendorId, uint32_t deviceId);
void *pciControllerAllocMemory(PCIController *pciController, PCIRegionSpace memoryType, uint64_t size, uint64_t alignment);