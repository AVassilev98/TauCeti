#pragma once

#include "utils.h"

typedef struct BlockDeviceGeometry
{
    uint32_t capacity;
    uint32_t sectorSize;
    uint32_t numSectors;
    uint32_t cylinders;
    uint32_t heads;
} BlockDeviceGeometry;

typedef struct IBlockDevice
{
    void *context;
    TCStatus(*initialize)(void *context);
    TCStatus(*getGeometry)(void *context, BlockDeviceGeometry *geometry);
    TCStatus(*flush)(void *context);
    TCStatus(*read)(void *context, size_t sectorIdx, uint8_t *buf, size_t numSectors);
    TCStatus(*write)(void *context, size_t sectorIdx, uint8_t *buf, size_t numSectors);
} IBlockDevice;

#define MAX_BLOCK_DEVICE_COUNT 64
typedef struct BlockDeviceGroup
{
    size_t numDevices;
    IBlockDevice blockDevices[MAX_BLOCK_DEVICE_COUNT];
} BlockDeviceGroup;
