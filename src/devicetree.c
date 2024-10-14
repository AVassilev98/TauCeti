#include "devicetree.h"
#include "utils.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "stdarg.h"


#define WORD_COUNT(struct) (sizeof(struct) / 4)
#define ROUND_UP(num, alignment) (((num + alignment - 1) / alignment) * alignment)
#define MAX_NODES 128
#define MAX_SUBNODES_PER_NODE 128
#define MAX_PROP_PER_NODE 16

typedef enum DeviceNodePropertyType
{
    PROP_TYPE_EMPTY,
    PROP_TYPE_U32,
    PROP_TYPE_U64,
    PROP_TYPE_STRING,
    PROP_TYPE_PROP_ENCODED_ARRAY,
    PROP_TYPE_PHANDLE_PROP_ENCODED_ARRAY,
    PROP_TYPE_PHANDLE,
    PROP_TYPE_STRINGLIST,
    PROP_TYPE_UNKNOWN,
    PROP_TYPE_COUNT,
} DeviceNodePropertyType;

typedef struct PropertyNameArray
{
    const char *propertyNames[32];
} PropertyNameArray;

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

typedef struct DeviceNodeProperty
{
    const char *propertyName;
    enum DeviceNodePropertyType propertyType;
    union {
        char *string;
        uint32_t u32;
        uint64_t u64;
        uint32_t *data;
    };
} DeviceNodeProperty;

typedef struct DeviceNode
{
    char *name;
    uint64_t address;
    uint32_t subNodeCount;
    struct DeviceNode *subNodes[MAX_SUBNODES_PER_NODE];
    uint32_t propertyCount;
    uint32_t propertyArrayIdx;
    DeviceNodeProperty properties[MAX_PROP_PER_NODE];
} DeviceNode;

typedef struct FlattenedDeviceTree
{
    uint32_t deviceCount;
    DeviceNode devices[MAX_NODES];
} FlattenedDeviceTree;
static FlattenedDeviceTree s_fdt = {};

typedef enum StructBlockNodeType {
    FDT_NODE_UNINITIALIZED = 0x0,
    FDT_BEGIN_NODE = 0x1,
    FDT_END_NODE = 0x2,
    FDT_PROP = 0x3,
    FDT_NOP = 0x4,
    FDT_END = 0x9,
} StructBlockNodeType;

typedef struct fdtHeader {
    uint32_t magic;           // Magic number: 0xd00dfeed
    uint32_t totalsize;       // Total size of the DTB blob
    uint32_t off_dt_struct;   // Offset to the structure block
    uint32_t off_dt_strings;  // Offset to the strings block
    uint32_t off_mem_rsvmap;  // Offset to the memory reservation block
    uint32_t version;         // Version of the DTB format
    uint32_t last_comp_version; // Last compatible version
    uint32_t boot_cpuid_phys; // Physical ID of the boot CPU
    uint32_t size_dt_strings; // Size of the strings block
    uint32_t size_dt_struct;  // Size of the structure block
} fdtHeader;

typedef struct fdtReserveEntry {
    uint64_t address;
    uint64_t size;
} fdtReserveEntry;

typedef struct fdtPropEntry  {
    uint32_t len;
    uint32_t nameOffs;
} fdtPropEntry;

static void _parseHeader(fdtHeader *out, fdtHeader *in)
{
    endianB2L_32(&out->magic,               &in->magic,             1);
    endianB2L_32(&out->totalsize,           &in->totalsize,         1);
    endianB2L_32(&out->off_dt_struct,       &in->off_dt_struct,     1);
    endianB2L_32(&out->off_dt_strings,      &in->off_dt_strings,    1);
    endianB2L_32(&out->off_mem_rsvmap,      &in->off_mem_rsvmap,    1);
    endianB2L_32(&out->version,             &in->version,           1);
    endianB2L_32(&out->last_comp_version,   &in->last_comp_version, 1);
    endianB2L_32(&out->boot_cpuid_phys,     &in->boot_cpuid_phys,   1);
    endianB2L_32(&out->size_dt_strings,     &in->size_dt_strings,   1);
    endianB2L_32(&out->size_dt_struct,      &in->size_dt_struct,    1);

    printf("========== DEVICE TREE HEADER ==========\n");
    printf("Magic Number: 0x%x\n",                          out->magic);
    printf("Total Size: 0x%x\n",                            out->totalsize);
    printf("Structure Block Offset: 0x%x\n",                out->off_dt_struct);
    printf("Structure Block Size: 0x%x\n",                  out->size_dt_struct);
    printf("Strings Block Offset: 0x%x\n",                  out->off_dt_strings);
    printf("Strings Block Size: 0x%x\n",                    out->size_dt_strings);
    printf("Memory Reservation Block Offset: 0x%x\n",       out->off_mem_rsvmap);
    printf("Version: 0x%x\n",                               out->version);
    printf("Backwards Compatible Up To Version: 0x%x\n",    out->last_comp_version);
    printf("Boot CPU Physical ID: 0x%x\n",                  out->boot_cpuid_phys);
    printf("========== DEVICE TREE HEADER ==========\n");
}

static void _parseMemoryReservationInfo(fdtReserveEntry *out, fdtReserveEntry *in)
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

void _fillDeviceNodePropertyField(DeviceNodeProperty *pDeviceNodeProperty, const char *propName, uint32_t *propData, uint32_t propLen)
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
            pDeviceNodeProperty->data = propData;
            break;
        case PROP_TYPE_PHANDLE_PROP_ENCODED_ARRAY:
            pDeviceNodeProperty->data = propData;
            break;
        case PROP_TYPE_EMPTY:
        case PROP_TYPE_UNKNOWN:
        case PROP_TYPE_COUNT:
          break;
        }
}

uint32_t _parseDeviceNodeProperty(DeviceNodeProperty *pDeviceNodeProperty, uint32_t *propStart, uint8_t *strBlockBase, size_t strBlockSize)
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

uint64_t hexStrToUint(char *str)
{
    uint64_t value = 0;
    while (*str == '0' || *str == 'X' || *str == 'x')
    {
        str++;
    }

    while (*str)
    {
        value *= 16;
        if (*str >= 'a' && *str <= 'f')
        {
            value += *str - 'a' + 10;
        }
        else if (*str >= 'A' && *str <= 'F')
        {
            value += *str - 'A' + 10;
        }
        else if (*str >= '0' && *str <= '9')
        {
            value += *str - '0';
        }
        else {
            return UINT64_MAX;
        }
        str++;
    }

    return value;
}

uint32_t _parseDeviceNodeName(DeviceNode *pDeviceNode, uint32_t *deviceStart)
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

uint32_t _parseDeviceNode(uint32_t *deviceStart, uint8_t *strBlockBase, size_t strBlockSize, uint32_t *pDeviceIdx)
{
    DeviceNode *pDeviceNode = &s_fdt.devices[*pDeviceIdx];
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
                pDeviceNode->subNodes[pDeviceNode->subNodeCount] = &s_fdt.devices[*pDeviceIdx];
                deviceNodeWordCount += _parseDeviceNode(&deviceStart[deviceNodeWordCount], strBlockBase, strBlockSize, pDeviceIdx);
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

static void _parseNodeStructure(uint32_t *structBlockBase, size_t structBlockSize, uint8_t *strBlockBase, size_t strBlockSize)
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
                structBlockIdx += _parseDeviceNode(&structBlockBase[structBlockIdx], strBlockBase, strBlockSize, &deviceIdx);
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
}

void _printWithDepth(uint32_t depth, char *line, ...)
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

void _printPropertyValue(DeviceNodeProperty *prop)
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

void _dumpDeviceNodeTreeRecurse(DeviceNode *rootDevice, uint32_t depth)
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

void _dumpDeviceNodeTree()
{
    printf("========== DEVICE TREE ==========\n");
    _dumpDeviceNodeTreeRecurse(&s_fdt.devices[0], 0);
    printf("========== DEVICE TREE ==========\n");
}

void parseDeviceTreeBlob(uint64_t addr)
{
    fdtHeader *header = (fdtHeader *)addr;
    _parseHeader(header, header);
    fdtReserveEntry *reserveEntries = (fdtReserveEntry *)((uint64_t)header + header->off_mem_rsvmap);

    _parseMemoryReservationInfo(reserveEntries, reserveEntries);
    _parseNodeStructure((uint32_t *)(addr + header->off_dt_struct), header->size_dt_struct, (uint8_t *)(addr + header->off_dt_strings), header->size_dt_strings);
    _dumpDeviceNodeTree();
}