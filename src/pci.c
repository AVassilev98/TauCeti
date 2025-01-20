#include "pci.h"
#include "devicetree.h"
#include "utils.h"
#include "regutils.h"
#include "printf.h"
#include "mmu.h"

static void _decodePCIRange(PCIRegionConfig *config, uint32_t addressCellCount, uint32_t sizeCellCount, uint32_t *data)
{
    uint32_t pciAddrConfig = 0;
    endianB2L_32(&pciAddrConfig, &data[0], 1);
    config->relocatable = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _RELOCATABLE);
    config->prefetchable = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _PREFETCHABLE);
    config->aliased = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _ALIASED);
    config->spaceCode = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _SPACE);
    config->busId = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _BUS_NUMBER);
    config->deviceId = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _DEVICE_NUMBER);
    config->functionId = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _FUNCTION_NUMBER);
    config->regNum = FIELD_GET(pciAddrConfig, PCI_REGION_ADDR_CONFIG, _REGISTER_NUMBER);

    data++;

    if (addressCellCount - 1 > 1)
    {
        uint64_t *addrs = (uint64_t *)data;
        endianB2L_64(&config->pciAddress, &addrs[0], 1);
        endianB2L_64(&config->cpuAddress, &addrs[1], 1);
        endianB2L_64(&config->size, &addrs[2], 1);
    }
    else
    {
        uint32_t *addrs = (uint32_t *)data;
        endianB2L_32((uint32_t *)&config->pciAddress, &addrs[0], 1);
        endianB2L_32((uint32_t *)&config->cpuAddress, &addrs[1], 1);
        endianB2L_32((uint32_t *)&config->size, &addrs[2], 1);
    }

    printf("======== REGION INFO ======== \n");
    printf("Relocatable %x\n", config->relocatable);
    printf("Prefetchable %x\n", config->prefetchable);
    printf("Aliased %x\n", config->aliased);
    printf("SpaceCode %x\n", config->spaceCode);
    printf("BusId %x\n", config->busId);
    printf("DeviceId %x\n", config->deviceId);
    printf("FunctionId %x\n", config->functionId);
    printf("regNum %x\n", config->regNum);
    printf("PCI Address %p\n", config->pciAddress);
    printf("CPU Address %p\n", config->cpuAddress);
    printf("Range Size %p\n", config->size);
    printf("======== REGION INFO ======== \n");
}

static PCIRegionConfig *pciControllerGetRegionByType(PCIController *pciController, PCIRegionSpace type)
{
    PCIRegionConfig *region = NULL;
    for (uint32_t i = 0; i < pciController->regionCount; i++)
    {
        if (pciController->pciRegions[i].spaceCode == type)
        {
            region = &pciController->pciRegions[i];
            break;
        }
    }
    return region;
}

void pciControllerDiscoverBarInfo(BarInfo *barInfo, volatile PCIConfig *header, uint32_t barIdx)
{
    volatile uint32_t *barAddr = &header->bar0 + barIdx;
    volatile uint32_t originalValue = *barAddr;
    *barAddr = 0xFFFFFFFF;
    volatile uint32_t newValue = *barAddr;
    uint32_t decodedValue = 1 + ~(newValue ^ originalValue);
    *barAddr = originalValue;
    

    barInfo->memtype = originalValue & 0x7 ? BAR_MEM_TYPE_64 : BAR_MEM_TYPE_32;
    barInfo->address = originalValue & 0xFFFFFFF0;
    barInfo->size = decodedValue;
}

static void pciControllerDiscoverDevices(PCIController *pciController)
{
    volatile PCIConfig *header = NULL;
    for (uint32_t bus = 0; bus < FIELD_SIZE(PCI_REGION_ADDR_CONFIG_BUS_NUMBER); bus++)
    {
        for (uint32_t device = 0; device < FIELD_SIZE(PCI_REGION_ADDR_CONFIG_DEVICE_NUMBER); device++)
        {
            for (uint32_t function = 0; function < FIELD_SIZE(PCI_REGION_ADDR_CONFIG_FUNCTION_NUMBER); function++)
            {
                header = pciControllerGetDeviceHeader(pciController, bus, device, function);
                if (header == NULL)
                {
                    continue;
                }
                header = mapDmaDevice(header, PAGE_SZ);
                if (header->deviceID != 0xffff && header->vendorID !=0xffff)
                {
                    pciController->pciDevices[pciController->deviceCount].pciConfig = header;
                    pciController->pciDevices[pciController->deviceCount].bus = bus;
                    pciController->pciDevices[pciController->deviceCount].device = device;
                    pciController->pciDevices[pciController->deviceCount].function = function;
                    printf("Found PCI Device with <vendorId:deviceId> -- (bus, device, function): %x:%x -- (%d, %d, %d)\n", header->vendorID, header->deviceID, bus, device, function);
                    for (uint32_t bar = 0; bar < MAX_PCI_BAR_COUNT; bar++)
                    {
                        BarInfo *barInfo = &pciController->pciDevices[pciController->deviceCount].barInfos[bar];
                        pciControllerDiscoverBarInfo(barInfo, header, bar);
                    }
                    pciController->deviceCount++;
                }
            }
        }
    }
}

void pciControllerConfigure(PCIController *pciController, DeviceTree *deviceTree)
{
    DeviceNode *pciNode = deviceTreeFindNode(deviceTree, "pci");
    CHECK_OR_RETURN(pciNode, "Could not find the pci device\n");

    DeviceNodeProperty *sizeCellCountProp = deviceNodeFindProperty(pciNode, "#size-cells");
    DeviceNodeProperty *interruptCellCountProp = deviceNodeFindProperty(pciNode, "#interrupt-cells");
    DeviceNodeProperty *addressCellCountProp = deviceNodeFindProperty(pciNode, "#address-cells");
    DeviceNodeProperty *rangesProp = deviceNodeFindProperty(pciNode, "ranges");
    DeviceNodeProperty *busRangeProp = deviceNodeFindProperty(pciNode, "bus-range");
    DeviceNodeProperty *dmaCoherentProp = deviceNodeFindProperty(pciNode, "dma-coherent");
    DeviceNodeProperty *regProp = deviceNodeFindProperty(pciNode, "reg");

    CHECK_OR_RETURN(sizeCellCountProp, "Could not find the #size-cells property\n");
    CHECK_OR_RETURN(interruptCellCountProp, "Could not find the #interrupt-cells property\n");
    CHECK_OR_RETURN(addressCellCountProp, "Could not find the #address-cells property\n");
    CHECK_OR_RETURN(rangesProp, "Could not find the ranges property\n");
    CHECK_OR_RETURN(busRangeProp, "Could not find the bus-range property\n");
    CHECK_OR_RETURN(regProp, "Could not find the reg property\n");
    pciController->dmaCoherent = dmaCoherentProp ? true : false;

    uint32_t rangeSizeCellCount = sizeCellCountProp->u32;
    uint32_t addressCellCount = addressCellCountProp->u32;

    uint64_t *regData = (uint64_t *)regProp->data;
    endianB2L_64(&pciController->regBase, &regData[0], 1);
    endianB2L_64(&pciController->regSize, &regData[1], 1);

    printf("PCI Reg data Count: %d < %p, %p >\n", regProp->numBytes, pciController->regBase, pciController->regSize);

    uint32_t *rangeCells = (uint32_t *)rangesProp->data;
    uint32_t numCells = rangesProp->numBytes / 4;
    uint32_t rangeSize = 1 + (addressCellCount - 1) * 2 + rangeSizeCellCount;
    for (uint32_t i = 0; i < numCells; pciController->regionCount++, i+=rangeSize)
    {
        _decodePCIRange(&pciController->pciRegions[pciController->regionCount], addressCellCount, rangeSizeCellCount, rangeCells + i);
    }

    pciControllerDiscoverDevices(pciController);
}

volatile PCIConfig *pciControllerGetDeviceHeader(PCIController *pciController, uint32_t bus, uint32_t device, uint32_t function)
{

    uint64_t offset = (((bus * 256) + (device * 8) + function) * 4096);
    CHECK_OR_RETURN_VAL(offset < pciController->regSize, NULL, "Out of bounds device!\n");
    uint64_t address = pciController->regBase + offset;
    return (volatile PCIConfig*)address;
}

PCIDevice *pciControllerFindDevice(PCIController *pciController, uint32_t vendorId, uint32_t deviceId)
{
    for (uint32_t i = 0; i < pciController->deviceCount; i++)
    {
        PCIDevice *device = &pciController->pciDevices[i];
        volatile PCIConfig *config = device->pciConfig;
        if (!config)
        {
            continue;
        }

        if (config->vendorID == vendorId && config->deviceID == deviceId)
        {
            return device;
        }
    }

    return NULL;
}

void *pciControllerAllocMemory(PCIController *pciController, PCIRegionSpace memoryType, uint64_t size, uint64_t alignment)
{
    PCIRegionConfig *region = pciControllerGetRegionByType(pciController, memoryType);
    uint64_t base = region->cpuAddress + region->used;
    uint64_t alignmentByteCount = 0;

    if (base % alignment != 0)
    {
        alignmentByteCount += ROUND_UP(base, alignment) - base;
    }
    uint64_t allocAddr = base + alignmentByteCount;
    uint64_t totalMemoryUsage = alignmentByteCount + size;
    if (region->used + totalMemoryUsage > region->size)
    {
        printf("Cannot allocate padding: %p and size %p\n", alignmentByteCount, size);
        return NULL;
    }
    region->used += totalMemoryUsage;
    return (void *)allocAddr;
}