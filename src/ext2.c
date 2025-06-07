#include "ext2.h"
#include "FCL_memory.h"
#include "block-device.h"
#include "kalloc.h"

#define EXT2_SUPERBLOCK_SECTOR_IDX 2

static inline size_t numBlockGroups(Ext2FS *fs)
{
    return ((fs->superBlock.numBlocks + fs->superBlock.numBlocksPerGroup - 1) / fs->superBlock.numBlocksPerGroup);
}

static inline size_t blockSize(Ext2FS *fs)
{
    return (1024 << fs->superBlock.log2BlockSz);
}

static inline size_t fragmentSize(Ext2FS *fs)
{
    return (1024 << fs->superBlock.log2FragSz);
}

TCStatus readExt2BlockNonBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks)
{
    BlockDeviceGeometry geometry = {};
    void *ctx = fs->pUnderlyingDev->blockDevFnTable.context;
    fs->pUnderlyingDev->blockDevFnTable.getGeometry(ctx, &geometry);
    size_t startLBA = fs->pUnderlyingDev->mbr.partitions[fs->partitionIdx].startLBA;

    uint32_t sectorsPerBlock = blockSize(fs) / geometry.sectorSize;
    uint32_t sectorIdx = startLBA + blockIdx * sectorsPerBlock;
    uint32_t numSectors = numBlocks * sectorsPerBlock;

    CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.read(ctx, sectorIdx, block, numSectors), "Failed to enqueue read\n");
    
    return STATUS_OK;
}

TCStatus readExt2BlockBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks)
{
    void *ctx = fs->pUnderlyingDev->blockDevFnTable.context;
    CHECK_OK_OR_RETURN(readExt2BlockNonBlocking(fs, block, blockIdx, numBlocks), "Failed to enqueue read\n");
    CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.flush(ctx), "VirtIO Read method failed\n");

    return STATUS_OK;
}

Ext2FS *createExt2FS(BlockDevice *bd, uint8_t partitionId)
{
    size_t startLBA = bd->mbr.partitions[partitionId].startLBA;
    BlockDeviceGeometry geometry = {};
    bd->blockDevFnTable.getGeometry(bd->blockDevFnTable.context, &geometry);

    MemoryDescriptor stagingBufferDescriptor = {
        .alignment = PAGE_SZ,
        .size = PAGE_SZ,
    };
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&stagingBufferDescriptor) == STATUS_OK, NULL, "Failed to allocate staging buffer\n");
    uint8_t *stagingBuffer = (uint8_t *)stagingBufferDescriptor.virtualAddr;

    bd->blockDevFnTable.read(bd->blockDevFnTable.context, startLBA + EXT2_SUPERBLOCK_SECTOR_IDX, stagingBuffer,
        ROUND_UP(1024, geometry.sectorSize) / geometry.sectorSize);
    bd->blockDevFnTable.flush(bd->blockDevFnTable.context);

    CHECK_OR_RETURN_VAL(((SuperBlock *)stagingBuffer)->ext2Sig == 0xef53, NULL, "EXT2 signature does not match!\n");

    SuperBlock *sb = (SuperBlock *)stagingBuffer;

    Ext2FS *fs = vmalloc(sizeof(Ext2FS));

    FCL_memcpy(&fs->superBlock, sb, sizeof(SuperBlock));
    fs->pUnderlyingDev = bd;
    fs->partitionIdx = partitionId;

    size_t blockGroupDescriptorTableSize = sizeof(GroupDescriptorEntry) * numBlockGroups(fs);
    size_t blockGroupDescriptorTableNumBlocks = (blockGroupDescriptorTableSize + blockSize(fs) - 1) / blockSize(fs);
    uint32_t blockDeviceGroupDescriptorTableBlockIdx = blockSize(fs) == 1024 ? 2 : 1;
    GroupDescriptorEntry *blockGroupDescriptorTable = vmalloc(blockGroupDescriptorTableSize);

    CHECK_OR_RETURN_VAL(pFreeMemDescriptor(&stagingBufferDescriptor) == STATUS_OK, NULL, "Failed to free staging buffer\n");


    
    stagingBufferDescriptor.size = blockSize(fs) * blockGroupDescriptorTableNumBlocks;
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&stagingBufferDescriptor) == STATUS_OK, NULL, "Failed to allocate staging buffer\n");
    CHECK_OR_RETURN_VAL(readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDescriptor.virtualAddr,
        blockDeviceGroupDescriptorTableBlockIdx, blockGroupDescriptorTableNumBlocks) == STATUS_OK, 
        NULL, "Failed to read group descriptor table\n");
    FCL_memcpy(blockGroupDescriptorTable, (uint8_t *)(stagingBufferDescriptor.virtualAddr), blockGroupDescriptorTableSize);
    fs->numBlockGroups = numBlockGroups(fs);
    fs->blockGroupDescriptorTable = blockGroupDescriptorTable;
    
    dumpExt2FS(fs);

    return fs;
}

static TCStatus allocateStagingBuffer(Ext2FS *fs, MemoryDescriptor *out, size_t numSectors)
{
    CHECK_OR_RETURN_VAL(out != NULL, STATUS_INVALID_ARG, "Memory Descriptor is null\n");
    CHECK_OR_RETURN_VAL(fs != NULL, STATUS_INVALID_ARG, "Filesystem is null\n");

    out->size = (1024 << fs->superBlock.log2BlockSz) * numSectors;
    out->alignment = PAGE_SZ;
    CHECK_OK_OR_RETURN(pAllocMemDescriptor(out), "Failed to allocate staging buffer\n");
    return STATUS_OK;
}

TCStatus readInodes(Ext2FS *fs, uint32_t *inodes, Inode *out, size_t inodeCount)
{
    MemoryDescriptor stagingBuffer = {};
    CHECK_OK_OR_RETURN(allocateStagingBuffer(fs, &stagingBuffer, 1), "Failed to allocate staging buffer\n");

    for (size_t i = 0; i < inodeCount; i++)
    {
        uint32_t blockGroupIdx = (inodes[i] - 1) / fs->superBlock.numInodesPerGroup;
        uint32_t inodeIdxInBlockGroup = (inodes[i] - 1) % fs->superBlock.numInodesPerGroup;
        uint32_t inodeByteOffset = inodeIdxInBlockGroup * fs->superBlock.inodeSize;
        uint32_t inodeBlockIdxInGroup = inodeByteOffset / (1024 << fs->superBlock.log2BlockSz);
        uint32_t inodeByteOffsetInBlock = inodeByteOffset % (1024 << fs->superBlock.log2BlockSz);

        uint32_t inodeTableStart = fs->blockGroupDescriptorTable[blockGroupIdx].inodeTableBlockIdx;

        CHECK_OK_OR_RETURN(readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr, inodeTableStart + inodeBlockIdxInGroup, 1),
            "Failed to read block descriptor group\n");
        
        FCL_memcpy(&out[i], (uint8_t *)(stagingBuffer.virtualAddr + inodeByteOffsetInBlock), sizeof(Inode));
    }

    return STATUS_OK;
}

#define EXT2_ROOT_INODE_IDX 2

TCStatus dumpExt2FS(Ext2FS *fs)
{
    MemoryDescriptor stagingBufferDesc = {};
    CHECK_OK_OR_RETURN(allocateStagingBuffer(fs, &stagingBufferDesc, 1), "Failed to allocate staging buffer\n");
    CHECK_OK_OR_RETURN(readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDesc.virtualAddr, EXT2_SUPERBLOCK_SECTOR_IDX + 1, 1), "Failed to read group descriptor table\n");

    printf("Mounting EXT2 Filesystem...\n");

    uint32_t inodeIdx = EXT2_ROOT_INODE_IDX;
    Inode inode = {};
    DirectoryEntry *dirEntry = NULL;

    uint8_t pathLen = 1;
    char path[256] = {"/"};

    // read root node
    readInodes(fs, &inodeIdx, &inode, 1);

    while (true)
    {
        switch (inode.type & INODE_TYPE_MASK)
        {
            case INODE_TYPE_DIRECTORY:
            {
                readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDesc.virtualAddr, inode.blockIdx[0], 1);
                // FCL_memcpy(&dirEntry, (uint8_t *)stagingBufferDesc.virtualAddr, inode.szLower);
                uint64_t dirEntryAddr = stagingBufferDesc.virtualAddr;
                dirEntry = (DirectoryEntry *)dirEntryAddr;
                while (dirEntry->inode == 2 || dirEntry->inode == 11)
                {
                    dirEntryAddr += dirEntry->size;
                    dirEntry = (DirectoryEntry *)(dirEntryAddr);
                }
                FCL_memcpy(&path[pathLen], dirEntry->name, dirEntry->nameLen);
                pathLen += dirEntry->nameLen;
                path[pathLen] = '\0';
                readInodes(fs, &dirEntry->inode, &inode, 1);
                break;
            }
            case INODE_TYPE_REGULAR_FILE:
            {
                printf("Reading file %s...\n", path);
                uint32_t numBlocks = (inode.szLower + blockSize(fs) - 1) / blockSize(fs);
                for (uint32_t i = 0; i < numBlocks; i++)
                {
                    readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDesc.virtualAddr, inode.blockIdx[i], 1);
                    for (uint32_t j = 0; j < blockSize(fs); j++)
                    {
                        printf("%c", ((char *)stagingBufferDesc.virtualAddr)[j]);
                    }
                }
                return STATUS_OK;
            }
            default:
                printf("Unsupported Inode type!\n");
        }
    }



    return STATUS_OK;
}