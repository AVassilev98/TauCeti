#include "devicetree.h"
#include "utils.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "stdarg.h"


#define WORD_COUNT(struct) (sizeof(struct) / 4)
#define ROUND_UP(num, alignment) (((num + alignment - 1) / alignment) * alignment)

const static PropertyNameArray s_standardProperties[PROP_TYPE_COUNT] = 
{
    [PROP_TYPE_EMPTY] = { .propertyNames = {
        "interrupt-controller",
        "dma-coherent",
    }},
    [PROP_TYPE_U32] = {.propertyNames = {
        "phandle",
        "#address-cells",
        "#size-cells",
        "virtual-reg",
        "#interrupt-cells",
        "value",
        "offset",
        "riscv,cboz-block-size",
        "riscv,cbom-block-size",
    }},
    [PROP_TYPE_U64] = {.propertyNames = {
    }},
    [PROP_TYPE_STRING] = {.propertyNames = {
        "model",
        "status",
        "name",
        "device_type",
        "riscv,isa",
    }},
    [PROP_TYPE_PROP_ENCODED_ARRAY] = {.propertyNames = {
        "reg",
        "ranges",
        "dma-ranges",
        "interrupts",
        "interrupt-map",
        "interrupt-map-mask",
    }},
    [PROP_TYPE_PHANDLE_PROP_ENCODED_ARRAY] = {.propertyNames = {
        "interrupts-extended",
    }},
    [PROP_TYPE_PHANDLE] = {.propertyNames = {
        "interrupt-parent"
    }},
    [PROP_TYPE_STRINGLIST] = {.propertyNames = {
        "compatible",
        "mmu-type"
    }},
    [PROP_TYPE_UNKNOWN] = {}
};

typedef enum StructBlockNodeType {
    FDT_NODE_UNINITIALIZED = 0x0,
    FDT_BEGIN_NODE = 0x1,
    FDT_END_NODE = 0x2,
    FDT_PROP = 0x3,
    FDT_NOP = 0x4,
    FDT_END = 0x9,
} StructBlockNodeType;

typedef struct fdtPropEntry  {
    uint32_t len;
    uint32_t nameOffs;
} fdtPropEntry;

static void _parseHeader(FlattenedDeviceTreeHeader *out, FlattenedDeviceTreeHeader *in)
{
    endianB2L_32(&out->magic,               &in->magic,             1);
    endianB2L_32(&out->totalSize,           &in->totalSize,         1);
    endianB2L_32(&out->deviceTableOffset,       &in->deviceTableOffset,     1);
    endianB2L_32(&out->stringTableOffset,      &in->stringTableOffset,    1);
    endianB2L_32(&out->memReservationTableOffset,      &in->memReservationTableOffset,    1);
    endianB2L_32(&out->version,             &in->version,           1);
    endianB2L_32(&out->lastCompatibleVersion,   &in->lastCompatibleVersion, 1);
    endianB2L_32(&out->bootCpuID,     &in->bootCpuID,   1);
    endianB2L_32(&out->stringTableSize,     &in->stringTableSize,   1);
    endianB2L_32(&out->deviceTableSize,      &in->deviceTableSize,    1);

    printf("========== DEVICE TREE HEADER ==========\n");
    printf("Magic Number: 0x%x\n",                          out->magic);
    printf("Total Size: 0x%x\n",                            out->totalSize);
    printf("Structure Block Offset: 0x%x\n",                out->deviceTableOffset);
    printf("Structure Block Size: 0x%x\n",                  out->deviceTableSize);
    printf("Strings Block Offset: 0x%x\n",                  out->stringTableOffset);
    printf("Strings Block Size: 0x%x\n",                    out->stringTableSize);
    printf("Memory Reservation Block Offset: 0x%x\n",       out->memReservationTableOffset);
    printf("Version: 0x%x\n",                               out->version);
    printf("Backwards Compatible Up To Version: 0x%x\n",    out->lastCompatibleVersion);
    printf("Boot CPU Physical ID: 0x%x\n",                  out->bootCpuID);
    printf("========== DEVICE TREE HEADER ==========\n");
}

static void _parseMemoryReservationInfo(FlattenedDeviceTreeMemoryReservation *out, FlattenedDeviceTreeMemoryReservation *in)
{
    printf("========== RESERVED MEMORY AREAS ==========\n");
    while (in->size != 0 || in->address != 0)
    {
        endianB2L_64(&out->address, &in->address,   1);
        endianB2L_64(&out->size,    &in->size,      1);
        printf("Reserved Address Range: 0x%p -> 0x%p\n", out->address, out->address + out->size);

        in++;
        out++;
    }
    printf("========== RESERVED MEMORY AREAS ==========\n");
}

static void _fillDeviceNodePropertyField(DeviceNodeProperty *pDeviceNodeProperty, const char *propName, uint32_t *propData, uint32_t propLen)
{
    DeviceNodePropertyType propType;
    bool propTypeFound = false;
    for (uint32_t i = 0; i < PROP_TYPE_COUNT; i++)
    {
        const char *standardPropName = NULL;
        for (uint32_t j = 0; (standardPropName = s_standardProperties[i].propertyNames[j]) != NULL; j++)
        {
            int cmp = strcmp(standardPropName, propName);
            if(!cmp)
            {
                // printf("%s, %s, %d \n", standardPropName, propName, cmp);
                propType = i;
                propTypeFound = true;
                break;
            }
        }

        if (propTypeFound)
        {
            break;
        }
    }

    if (!propTypeFound)
    {
        printf("Could not find the prop type for property %s in the standard types\n", propName);
        pDeviceNodeProperty->propertyType = PROP_TYPE_UNKNOWN;
        return;
    }

    pDeviceNodeProperty->propertyType = propType;
    switch (propType)
    {
        case PROP_TYPE_U32:
        case PROP_TYPE_PHANDLE:
            endianB2L_32(&pDeviceNodeProperty->u32, propData, 1);
            break;
        case PROP_TYPE_U64:
            endianB2L_64(&pDeviceNodeProperty->u64, (uint64_t *)propData, 1);
            break;
        case PROP_TYPE_STRING:
        case PROP_TYPE_STRINGLIST:
            pDeviceNodeProperty->string = (char *)propData;
            break;
        case PROP_TYPE_PROP_ENCODED_ARRAY:
            pDeviceNodeProperty->data = (uint8_t *)propData;
            pDeviceNodeProperty->numBytes = propLen;
            break;
        case PROP_TYPE_PHANDLE_PROP_ENCODED_ARRAY:
            pDeviceNodeProperty->data = (uint8_t *)propData;
            pDeviceNodeProperty->numBytes = propLen;
            break;
        case PROP_TYPE_EMPTY:
        case PROP_TYPE_UNKNOWN:
        case PROP_TYPE_COUNT:
          break;
        }
}

static uint32_t _parseDeviceNodeProperty(DeviceNodeProperty *pDeviceNodeProperty, uint32_t *propStart, uint8_t *strBlockBase, size_t strBlockSize)
{
    uint32_t propLen = WORD_COUNT(fdtPropEntry);
    fdtPropEntry prop = {};
    endianB2L_32(&prop.len, &propStart[0], 1);
    endianB2L_32(&prop.nameOffs, &propStart[1], 1);

    if (prop.nameOffs >= strBlockSize)
    {
        printf("property string offset runs off the end of the string block!\n");
    }
    pDeviceNodeProperty->propertyName = (char *)&strBlockBase[prop.nameOffs];
    _fillDeviceNodePropertyField(pDeviceNodeProperty, pDeviceNodeProperty->propertyName, propStart + propLen, prop.len);
    uint32_t propByteCount = ROUND_UP(prop.len, 4);
    uint32_t propWordCount = propByteCount >> 2;
    uint32_t totalPropLen = propLen + propWordCount;
    return totalPropLen;
};

static uint32_t _parseDeviceNodeName(DeviceNode *pDeviceNode, uint32_t *deviceStart)
{
    char *str = (char *)deviceStart;
    uint32_t characterCount = 1; // at least one character for null terminator

    pDeviceNode->address = 0;
    if (str[0] == '\0')
    {
        pDeviceNode->name = "/";
    }
    else 
    {
        pDeviceNode->name = str;
    }

    while (*str)
    {
        if (*str == '@')
        {
            *str = '\0';
            pDeviceNode->address = hexStrToUint(str + 1);
        }

        characterCount++;
        str++;
    }

    return ROUND_UP(characterCount, 4) / 4;
}

static uint32_t _parseDeviceNode(DeviceTree *deviceTree, uint32_t *deviceStart, uint8_t *strBlockBase, size_t strBlockSize, uint32_t *pDeviceIdx)
{
    DeviceNode *pDeviceNode = &deviceTree->devices[*pDeviceIdx];
    (*pDeviceIdx)++;
    StructBlockNodeType nodeType = FDT_NODE_UNINITIALIZED;
    uint32_t deviceNodeWordCount = _parseDeviceNodeName(pDeviceNode, deviceStart);

    while (nodeType != FDT_END_NODE)
    {
        endianB2L_32(&nodeType, &deviceStart[deviceNodeWordCount], 1);
        deviceNodeWordCount++;
        switch (nodeType)
        {
            case FDT_NODE_UNINITIALIZED:
                printf("Uninitialized node found\n");
                break;
            case FDT_BEGIN_NODE:
                pDeviceNode->subNodes[pDeviceNode->subNodeCount] = &deviceTree->devices[*pDeviceIdx];
                deviceNodeWordCount += _parseDeviceNode(deviceTree, &deviceStart[deviceNodeWordCount], strBlockBase, strBlockSize, pDeviceIdx);
                pDeviceNode->subNodeCount++;
                break;
            case FDT_PROP:
                deviceNodeWordCount += _parseDeviceNodeProperty(&pDeviceNode->properties[pDeviceNode->propertyCount], &deviceStart[deviceNodeWordCount], strBlockBase, strBlockSize);
                pDeviceNode->propertyCount++;
                break;
            case FDT_END:
                printf("Tree end found while parsing device node\n");
            case FDT_NOP:
            case FDT_END_NODE:
                break;
            default:
                printf("Unrecognized Node Found: 0x%x\n", deviceStart[deviceNodeWordCount]);
        }
    }
    return deviceNodeWordCount;
}

static void _parseNodeStructure(DeviceTree *deviceTree, uint32_t *structBlockBase, size_t structBlockSize, uint8_t *strBlockBase, size_t strBlockSize)
{
    uint32_t deviceIdx = 0;
    uint32_t structBlockIdx = 0;
    StructBlockNodeType nodeType = FDT_NODE_UNINITIALIZED;
    while (nodeType != FDT_END)
    {
        endianB2L_32(&nodeType, &structBlockBase[structBlockIdx], 1);
        structBlockIdx++;
        switch (nodeType)
        {
            case FDT_NODE_UNINITIALIZED:
                printf("Uninitialized node found\n");
                break;
            case FDT_BEGIN_NODE:
                structBlockIdx += _parseDeviceNode(deviceTree, &structBlockBase[structBlockIdx], strBlockBase, strBlockSize, &deviceIdx);
                break;
            case FDT_END_NODE:
                printf("Outer level end node found\n");
                break;
            case FDT_PROP:
                printf("Outer level node property found\n");
                break;
            case FDT_NOP:
            case FDT_END:
                break;
            default:
                printf("Unrecognized node type\n");
        }
    }
    printf("Total Devices Parsed: %d\n", deviceIdx);
    deviceTree->deviceCount = deviceIdx;
}

static void _printWithDepth(uint32_t depth, char *line, ...)
{
    static const uint32_t depthWidth = 8;
    va_list args;
    for (uint32_t i = 0; i < depthWidth * depth; i++)
    {
        printf(" ");
    }
    va_start(args, line);
    vprintf(line, args);
    va_end(args);
}

static void _printPropertyValue(DeviceNodeProperty *prop)
{
    switch (prop->propertyType) {
        case PROP_TYPE_EMPTY:
            printf("True");
            return;
        case PROP_TYPE_PHANDLE:
        case PROP_TYPE_U32:
            printf("%x", prop->u32);
            return;
        case PROP_TYPE_U64:
            printf("%p", prop->u64);
            return;
        case PROP_TYPE_PROP_ENCODED_ARRAY:
        case PROP_TYPE_PHANDLE_PROP_ENCODED_ARRAY:
            printf("<encoded data>");
            return;
        case PROP_TYPE_STRINGLIST:
        case PROP_TYPE_STRING:
            printf("%s", prop->string);
            return;
        case PROP_TYPE_UNKNOWN:
            printf("<unknown>");
            return;
        case PROP_TYPE_COUNT:
            return;
        }
}

static void _dumpDeviceNodeTreeRecurse(DeviceNode *rootDevice, uint32_t depth)
{
    _printWithDepth(depth, "Device Start: %s\n", rootDevice->name);
    _printWithDepth(depth, "Device Base Address 0x%x\n", rootDevice->address);
    for (uint32_t i = 0; i < rootDevice->propertyCount; i++)
    {
        DeviceNodeProperty *prop = &rootDevice->properties[i];
        _printWithDepth(depth + 1, "Property: %s: ", prop->propertyName);
        _printPropertyValue(prop);
        print("\n");
    }
    _printWithDepth(depth, "Device End: %s\n", rootDevice->name);
    for (uint32_t i = 0; i < rootDevice->subNodeCount; i++)
    {
        _dumpDeviceNodeTreeRecurse(rootDevice->subNodes[i], depth + 1);
    }
}

void deviceTreePrint(DeviceTree *FlattenedDeviceTree)
{
    printf("========== DEVICE TREE ==========\n");
    _dumpDeviceNodeTreeRecurse(&FlattenedDeviceTree->devices[0], 0);
    printf("========== DEVICE TREE ==========\n");
}

void deviceTreeParseBlob(DeviceTree *deviceTree, uint64_t addr)
{
    FlattenedDeviceTreeHeader *rawHeader = (FlattenedDeviceTreeHeader *)addr;
    _parseHeader(&deviceTree->header, rawHeader);
    FlattenedDeviceTreeMemoryReservation *reserveEntries = (FlattenedDeviceTreeMemoryReservation *)((uint64_t)rawHeader + deviceTree->header.memReservationTableOffset);

    _parseMemoryReservationInfo(reserveEntries, reserveEntries);
    _parseNodeStructure(
        deviceTree,
        (uint32_t *)(addr + deviceTree->header.deviceTableOffset),
        deviceTree->header.deviceTableSize,
        (uint8_t *)(addr + deviceTree->header.stringTableOffset),
        deviceTree->header.stringTableSize
    );
}

DeviceNode *deviceTreeFindNode(DeviceTree *deviceTree, const char *nodeName)
{
    for (uint32_t i = 0; i < deviceTree->deviceCount; i++)
    {
        DeviceNode *node = &deviceTree->devices[i];
        if (!strcmp(node->name, nodeName))
        {
            return node;
        }
    }
    return NULL;
}

DeviceNodeProperty *deviceNodeFindProperty(DeviceNode *deviceNode, const char *propName)
{
    for (uint32_t i = 0; i < deviceNode->propertyCount; i++)
    {
        DeviceNodeProperty *prop = &deviceNode->properties[i];
        if (!strcmp(prop->propertyName, propName))
        {
            return prop;
        }
    }
    return NULL;
}
