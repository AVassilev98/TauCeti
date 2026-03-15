#include "block-device.h"
#include "FCL_memory.h"
#include "kalloc.h"
#include "utils.h"
#include "virtio.h"
#include "ext2.h"
#include "vfs_test.h"

BlockDeviceGroup s_deviceGroup;

BlockDeviceGroup *getBlockDeviceGroup()
{
    return &s_deviceGroup;
}

struct __attribute__((packed)) GPTHeader {
    uint64_t signature;        // "EFI PART" == 0x5452415020494645
    uint32_t revision;
    uint32_t headerSize;
    uint32_t headerCRC32;
    uint32_t reserved;
    uint64_t currentLBA;
    uint64_t backupLBA;
    uint64_t firstUsableLBA;
    uint64_t lastUsableLBA;
    uint8_t  diskGUID[16];
    uint64_t partEntryStartLBA;
    uint32_t numPartEntries;
    uint32_t partEntrySize;
    uint32_t partEntryArrayCRC32;
};

struct GPTPartitionEntry {
    uint8_t  typeGUID[16];
    uint8_t  uniqueGUID[16];
    uint64_t firstLBA;
    uint64_t lastLBA;
    uint64_t attributes;
    uint16_t name[36]; // UTF-16
};


static TCStatus initMBR(BlockDevice *blockDevice)
{
    BlockDeviceGeometry geometry = {};
    IBlockDevice *blockDevIface = &blockDevice->blockDevFnTable;
    CHECK_OK_OR_RETURN(blockDevIface->getGeometry(blockDevIface->context, &geometry), "Failed to get Device Geometry\n");

    MemoryDescriptor stagingBufMemDesc = {
        .alignment = PAGE_SZ,
        .size = geometry.sectorSize,
    };
    CHECK_OK_OR_RETURN(pAllocMemDescriptor(&stagingBufMemDesc), "Failed to allocate MBR staging buffer\n");
    CHECK_OK_OR_RETURN(blockDevIface->read(blockDevIface->context, 0, (uint8_t *)stagingBufMemDesc.virtualAddr, 1), "Failed to enqueue read request\n");
    CHECK_OK_OR_RETURN(blockDevIface->flush(blockDevIface->context), "Failed to flush block device\n");
    FCL_memcpy(&blockDevice->mbr, (void *)stagingBufMemDesc.virtualAddr, geometry.sectorSize);
    CHECK_OK_OR_RETURN(pFreeMemDescriptor(&stagingBufMemDesc), "Failed to free MBR staging buffer\n");
    return STATUS_OK;
}

#define MBR_PARTITION_TYPE_LINUX 0x83
TCStatus blockDeviceGroupInitialize()
{
    VirtIODeviceGroup *deviceList = getVirtIODeviceGroup();
    for (size_t i = 0; i < deviceList->deviceCount; i++)
    {
        VirtIODevice *virtioDevice = deviceList->virtIODevices[i];
        if (virtioDevice->deviceType != VIRTIO_DEVICE_TYPE_BLOCK)
        {
            continue;
        }

        BlockDevice *blockDevice = &s_deviceGroup.blockDevices[s_deviceGroup.numDevices];
        VFSSuperBlock *sb = s_deviceGroup.superblocks[s_deviceGroup.numDevices];
        CHECK_OK_OR_CONTINUE(bindVirtIOBlockDevice(&blockDevice->blockDevFnTable, virtioDevice), "Failed to bind VirtIO to block fn table\n");
        CHECK_OK_OR_CONTINUE(initMBR(blockDevice), "Could not init MBR\n");

        for (size_t i = 0; i < NUM_MBR_PARTITIONS; i++)
        {
            MBRPartitionEntry *partitionEntry = &blockDevice->mbr.partitions[i];
            switch (partitionEntry->partitionType)
            {
                case MBR_PARTITION_TYPE_LINUX:
                    sb = mountExt2FS(NULL, blockDevice, i, NULL);
                    CHECK_OR_RETURN_VAL(sb != NULL, STATUS_RESOURCE_UNAVAILABLE, "Failed to mount EXT2 filesytem %u\n", blockDevice->mbr.signature);
                    s_deviceGroup.superblocks[s_deviceGroup.numDevices] = sb;
                    s_deviceGroup.mounted[s_deviceGroup.numDevices] = true;
                    break;
                default:
                    break;
            }
            printf("Block device: %d, partition type 0x%x\n", s_deviceGroup.numDevices, partitionEntry->partitionType);
        }
        s_deviceGroup.numDevices++;
    }

    return STATUS_OK;
}