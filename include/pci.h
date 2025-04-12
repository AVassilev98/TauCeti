#pragma once

#include "devicetree.h"
#include "stdbool.h"
#include "stddef.h"
#include "utils.h"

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

typedef enum PCICapabilityID : uint8_t
{
    PCI_CAPABILITY_ID_NULL                            = 0x00,
    PCI_CAPABILITY_ID_POWER_MANAGEMENT_IFACE          = 0x01,
    PCI_CAPABILITY_ID_AGP                             = 0x02,
    PCI_CAPABILITY_ID_VPD                             = 0x03,
    PCI_CAPABILITY_ID_SLOT_ID                         = 0x04,
    PCI_CAPABILITY_ID_MSI                             = 0x05,
    PCI_CAPABILITY_ID_COMPACT_HOT_SWAP                = 0x06,
    PCI_CAPABILITY_ID_PCIX                            = 0x07,
    PCI_CAPABILITY_ID_HYPERTRANSPORT                  = 0x08,
    PCI_CAPABILITY_ID_VENDOR_SPECIFIC                 = 0x09,
    PCI_CAPABILITY_ID_DEBUG_PORT                      = 0x0A,
    PCI_CAPABILITY_ID_CPCI_CRC                        = 0x0B,
    PCI_CAPABILITY_ID_PCI_HOT_PLUG                    = 0x0C,
    PCI_CAPABILITY_ID_BRIDGE_SUBSYSTEM_VENDOR_ID      = 0x0D,
    PCI_CAPABILITY_ID_AGP_8X                          = 0x0E,
    PCI_CAPABILITY_ID_SECURE_DEVICE                   = 0x0F,
    PCI_CAPABILITY_ID_PCI_EXPRESS                     = 0x10,
    PCI_CAPABILITY_ID_MSI_X                           = 0x11,
    PCI_CAPABILITY_ID_SATA_CONFIG                     = 0x12,
    PCI_CAPABILITY_ID_ADVANCED_FEATURES               = 0x13,
    PCI_CAPABILITY_ID_ENHANCED_ALLOCATION             = 0x14,
    PCI_CAPABILITY_ID_FLATTENING_PORTAL_BRIDGE        = 0x15,

    // Reserved for future use: 0x16–0x7F
    // Vendor-specific: 0x80–0xFF
} PCICapabilityID;

typedef struct PCICapabilityNode
{
    PCICapabilityID capabilityID;
    uint8_t next;
    uint8_t capabilityLen;
    uint8_t data[];
} PCICapabilityNode;

typedef struct PCIConfig {
    uint16_t vendorID;
    uint16_t deviceID;
    uint16_t command;
    uint16_t status;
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
    uint16_t subsystemID;
    uint32_t expansionRomBase;
    uint8_t  capabilitiesPointer;   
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

PCIController *pciControllerGet();
void pciControllerInitialize(PCIController *pciController, DeviceTree *deviceTree);
volatile PCIConfig *pciControllerGetDeviceHeader(PCIController *pciController, uint32_t bus, uint32_t device, uint32_t function);
TCStatus pciControllerFindDevice(PCIController *pciController, uint32_t vendorId, uint32_t deviceId, PCIDevice **deviceArray, size_t *deviceCount);
void *pciControllerAllocMemory(PCIController *pciController, PCIRegionSpace memoryType, uint64_t size, uint64_t alignment);
TCStatus pciControllerDeviceMapBar(PCIController *pciController, PCIDevice *device, uint32_t barIdx);

typedef struct PCIDeviceCapIterator PCIDeviceCapIterator;

PCIDeviceCapIterator *pciDeviceGetCapabilityDataIterator(PCIDevice *device);
void *pciDeviceReadBarOffset(PCIDevice *device, uint8_t barIdx, size_t offset);

PCICapabilityNode *pciDeviceCapIteratorGetData(PCIDeviceCapIterator *it);
PCIDeviceCapIterator *pciDeviceCapIteratorNext(PCIDevice *device, PCIDeviceCapIterator *it);
bool pciDeviceCapIteratorEnd(PCIDeviceCapIterator *it);
