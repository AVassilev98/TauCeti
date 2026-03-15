#pragma once

#include "utils.h"

typedef struct MBRPartitionEntry MBRPartitionEntry;
typedef struct BlockDeviceGeometry BlockDeviceGeometry;
typedef struct IBlockDevice IBlockDevice;
typedef struct BlockDevice BlockDevice;
typedef struct BlockDeviceGroup BlockDeviceGroup;
typedef struct VFSSuperBlock VFSSuperBlock;

typedef struct __attribute__((packed)) MBRPartitionEntry {
    uint8_t  bootIndicator;    // 0x80 = bootable, 0x00 = non-bootable
    uint8_t  startCHS[3];      // Starting Cylinder-Head-Sector (legacy)
    uint8_t  partitionType;    // Partition type (e.g. 0x83 = Linux)
    uint8_t  endCHS[3];        // Ending CHS (legacy)
    uint32_t startLBA;         // Starting sector (relative to disk)
    uint32_t totalSectors;     // Number of sectors in partition
} MBRPartitionEntry;

#define NUM_MBR_PARTITIONS 4
typedef struct __attribute__((packed)) MBR {
    uint8_t bootloader[446];                         // Bootstrap code
    struct MBRPartitionEntry partitions[NUM_MBR_PARTITIONS];          // Partition table
    uint16_t signature;                              // 0xAA55
} MBR;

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

typedef struct BlockDevice
{
    IBlockDevice blockDevFnTable;
    MBR mbr;
} BlockDevice;

#define MAX_BLOCK_DEVICE_COUNT 64
typedef struct BlockDeviceGroup
{
    size_t numDevices;
    BlockDevice blockDevices[MAX_BLOCK_DEVICE_COUNT];
    VFSSuperBlock *superblocks[MAX_BLOCK_DEVICE_COUNT];
    bool mounted[MAX_BLOCK_DEVICE_COUNT];
} BlockDeviceGroup;

TCStatus blockDeviceGroupInitialize();
BlockDeviceGroup *getBlockDeviceGroup();
