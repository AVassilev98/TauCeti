#pragma once
#include "stdint.h"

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

typedef struct DeviceNodeProperty
{
    const char *propertyName;
    enum DeviceNodePropertyType propertyType;
    union {
        char *string;
        uint32_t u32;
        uint64_t u64;
        struct {
            uint32_t numBytes;
            uint8_t *data;
        };
    };
} DeviceNodeProperty;

typedef struct DeviceNode
{
    char *name;
    uint64_t address;
    uint32_t subNodeCount;
    struct DeviceNode *subNodes[MAX_SUBNODES_PER_NODE];
    uint32_t propertyCount;
    DeviceNodeProperty properties[MAX_PROP_PER_NODE];
} DeviceNode;

// For more information on the Flattened Device Tree format, reference https://devicetree-specification.readthedocs.io/en/stable/flattened-format.html
typedef struct FlattenedDeviceTreeHeader {
    uint32_t magic; // Magic number: 0xd00dfeed
    uint32_t totalSize;
    uint32_t deviceTableOffset;
    uint32_t stringTableOffset;
    uint32_t memReservationTableOffset;
    uint32_t version;
    uint32_t lastCompatibleVersion;
    uint32_t bootCpuID;
    uint32_t stringTableSize;
    uint32_t deviceTableSize;
} FlattenedDeviceTreeHeader;

typedef struct FlattenedDeviceTreeMemoryReservation {
    uint64_t address;
    uint64_t size;
} FlattenedDeviceTreeMemoryReservation;


typedef struct FlattenedDeviceTree
{
    FlattenedDeviceTreeHeader header;

    uint32_t deviceCount;
    DeviceNode devices[MAX_NODES];
} DeviceTree;

void deviceTreeParseBlob(DeviceTree *deviceTree, uint64_t addr);
void deviceTreePrint(DeviceTree *deviceTree);
DeviceNode *deviceTreeFindNode(DeviceTree *deviceTree, const char *nodeName);
DeviceNodeProperty *deviceNodeFindProperty(DeviceNode *deviceNode, const char *propName);
