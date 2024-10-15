#include "pci.h"
#include "devicetree.h"
#include "utils.h"
#include "regutils.h"

#define CHECK_OR_RETURN(cond, ...) {        \
    if (!(cond))                            \
    {                                       \
        printf(__VA_ARGS__);                \
        return;                             \
    }                                       \
}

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
}