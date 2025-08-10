#include "ext2.h"
#include "FCL_bitvector.h"
#include "FCL_error.h"
#include "FCL_memory.h"
#include "block-device.h"
#include "kalloc.h"
#include "vfs.h"
#include "FCL_string.h"

#define EXT2_SUPERBLOCK_SECTOR_IDX 2
#define EXT2_MAGIC_NUMBER 0xef53

static void killExt2FS(struct VFSSuperBlock *sb)
{

}

static const FCL_StringView ext2FSFclStr = FCL_STRING_VIEW("EXT2");

struct VFSSuperBlock *mountExt2FS(void *fsType, BlockDevice *bd, unsigned partitionId, void *data);

struct VFSFileSystemType ext2FileSystemType = {
    .mount = NULL,
    .kill_sb = killExt2FS,
    .name = &ext2FSFclStr
};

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

typedef enum BlockIOOperation
{
    BLOCK_IO_OP_READ,
    BLOCK_IO_OP_WRITE,
} BlockIOOperation;

TCStatus opExt2BlockNonBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks, BlockIOOperation op)
{
    BlockDeviceGeometry geometry = {};
    void *ctx = fs->pUnderlyingDev->blockDevFnTable.context;
    fs->pUnderlyingDev->blockDevFnTable.getGeometry(ctx, &geometry);
    size_t startLBA = fs->pUnderlyingDev->mbr.partitions[fs->partitionIdx].startLBA;

    uint32_t sectorsPerBlock = blockSize(fs) / geometry.sectorSize;
    uint32_t sectorIdx = startLBA + blockIdx * sectorsPerBlock;
    uint32_t numSectors = numBlocks * sectorsPerBlock;

    switch (op)
    {
        case BLOCK_IO_OP_READ:
            CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.read(ctx, sectorIdx, block, numSectors), "Failed to enqueue read\n");
            break;
        case BLOCK_IO_OP_WRITE:
            CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.write(ctx, sectorIdx, block, numSectors), "Failed to enqueue write\n");
            break;
        default:
            return STATUS_UNSUPPORTED;
    }

    
    return STATUS_OK;
}

TCStatus readExt2BlockBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks)
{
    void *ctx = fs->pUnderlyingDev->blockDevFnTable.context;
    CHECK_OK_OR_RETURN(opExt2BlockNonBlocking(fs, block, blockIdx, numBlocks, BLOCK_IO_OP_READ), "Failed to enqueue read\n");
    CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.flush(ctx), "VirtIO Read method failed\n");

    return STATUS_OK;
}

TCStatus writeExt2BlockBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks)
{
    void *ctx = fs->pUnderlyingDev->blockDevFnTable.context;
    CHECK_OK_OR_RETURN(opExt2BlockNonBlocking(fs, block, blockIdx, numBlocks, BLOCK_IO_OP_WRITE), "Failed to enqueue write\n");
    CHECK_OK_OR_RETURN(fs->pUnderlyingDev->blockDevFnTable.flush(ctx), "VirtIO Write method failed\n");

    return STATUS_OK;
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

TCStatus readExt2Inodes(Ext2FS *fs, uint32_t *inodes, Ext2Inode *out, size_t inodeCount)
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
        
        FCL_memcpy(&out[i], (uint8_t *)(stagingBuffer.virtualAddr + inodeByteOffsetInBlock), sizeof(Ext2Inode));
    }

    CHECK_OK_OR_RETURN(pFreeMemDescriptor(&stagingBuffer), "Failed to free inode memory descriptor");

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
    Ext2Inode inode = {};
    Ext2DirectoryEntry *dirEntry = NULL;

    uint8_t pathLen = 1;
    char path[256] = {"/"};

    // read root node
    readExt2Inodes(fs, &inodeIdx, &inode, 1);

    while (true)
    {
        switch (inode.type & INODE_TYPE_MASK)
        {
            case INODE_TYPE_DIRECTORY:
            {
                readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDesc.virtualAddr, inode.blockIdx[0], 1);
                uint64_t dirEntryAddr = stagingBufferDesc.virtualAddr;
                dirEntry = (Ext2DirectoryEntry *)dirEntryAddr;
                while (dirEntry->inode == 2 || dirEntry->inode == 11)
                {
                    dirEntryAddr += dirEntry->size;
                    dirEntry = (Ext2DirectoryEntry *)(dirEntryAddr);
                }
                FCL_memcpy(&path[pathLen], dirEntry->name, dirEntry->nameLen);
                pathLen += dirEntry->nameLen;
                path[pathLen] = '\0';
                readExt2Inodes(fs, &dirEntry->inode, &inode, 1);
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
                printf("Unsupported Ext2Inode type!\n");
        }
    }


    return STATUS_OK;
}

TCStatus ext2FillVfsInode(Ext2FS *ext2, Ext2Inode *inode, VFSInode *out)
{
    *out = (VFSInode){
        .underlying = inode,
        .ops = NULL
    };

    return STATUS_OK;
}

VFSInode *allocExt2Inode(struct VFSSuperBlock *sb)
{
    Ext2FS *ext2 = (Ext2FS *)sb->underlying;
    size_t freeInodeIdx = SIZE_MAX;
    size_t blockGroupIndex = SIZE_MAX;
    TCStatus status = STATUS_OK;
    VFSInode *foundInode = NULL;

    FCL_BitVector intrusiveInodeBitVector = {};
    MemoryDescriptor stagingBufferDescriptor = {};
    CHECK_OR_RETURN_VAL(allocateStagingBuffer(ext2, &stagingBufferDescriptor, 1) == STATUS_OK, NULL, "Failed to allocate staging buffer\n");
    uint8_t *stagingBuffer = (uint8_t *)stagingBufferDescriptor.virtualAddr;
    FCL_bitvector_init_intrusive(NULL, &intrusiveInodeBitVector, (uint64_t *)stagingBuffer, blockSize(ext2) * FCL_NUM_BITS(uint64_t));

    FCL_Error inodeFoundStatus = FCL_ERROR_NOT_FOUND;
    for (blockGroupIndex = 0; blockGroupIndex < ext2->numBlockGroups; blockGroupIndex++)
    {
        Ext2GroupDescriptorEntry *entry = &ext2->blockGroupDescriptorTable[blockGroupIndex];
        readExt2BlockBlocking(ext2, (uint8_t *)intrusiveInodeBitVector.bits, entry->inodeUsageBitmapIdx, 1);

        inodeFoundStatus = FCL_bitvector_get_next_cleared(&intrusiveInodeBitVector, 0, &freeInodeIdx);
        if (inodeFoundStatus == FCL_OK)
        {
            FCL_bitvector_set(&intrusiveInodeBitVector, freeInodeIdx, true);
            freeInodeIdx++;
            *intrusiveInodeBitVector.bits = 0xabcdef;
            writeExt2BlockBlocking(ext2, (uint8_t *)intrusiveInodeBitVector.bits, entry->inodeUsageBitmapIdx, 1);
            FCL_memset(intrusiveInodeBitVector.bits, 0, 4096);
            readExt2BlockBlocking(ext2, (uint8_t *)intrusiveInodeBitVector.bits, entry->inodeUsageBitmapIdx, 1);
            break;
        }
    }

    if (inodeFoundStatus != FCL_OK)
    {
        status = STATUS_NOT_FOUND;
        goto cleanup;
    }

    Ext2Inode *ext2Inode = vmalloc(sizeof(Ext2Inode));
    if (ext2Inode == NULL)
    {
        status = STATUS_BAD_ALLOC;
        goto cleanup;
    }
    CHECK_OK_OR_GOTO(status, readExt2Inodes(ext2, (uint32_t *)&freeInodeIdx, ext2Inode, 1), cleanup, "Failed to read Ext2Inodes");
    
    VFSInode *vfsInode = vmalloc(sizeof(VFSInode));
    if (vfsInode == NULL)
    {
        status = STATUS_BAD_ALLOC;
        goto cleanup;
    }
    CHECK_OK_OR_GOTO(status, ext2FillVfsInode(ext2, ext2Inode, vfsInode), cleanup, "Failed to fill VFS Inode");

    foundInode = vfsInode;

cleanup:
    if (status != STATUS_OK)
    {
        if (vfsInode != NULL) { vfree(vfsInode); }
        if (ext2Inode != NULL) { vfree(ext2Inode); }
    }
    FCL_bitvector_destroy_intrusive(&intrusiveInodeBitVector);
    if (stagingBuffer) {
        pFreeMemDescriptor(&stagingBufferDescriptor);
    }

    return foundInode;
}

// static const VFSSuperBlockOpTable EXT2SuperBlockOpTable = {
    // struct VFSInode *(*allocInode)(struct VFSSuperBlock *sb);
    // void (*destroyInode)(struct VFSInode *);
    // void (*freeInode)(struct VFSInode *);

    // void (*dirtyInode) (struct VFSInode *, int flags);
    // int (*writeInode) (struct VFSInode *);
// };

struct VFSSuperBlock *mountExt2FS(void *fsType, BlockDevice *bd, unsigned partitionId, void *data)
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

    CHECK_OR_RETURN_VAL(((Ext2SuperBlock *)stagingBuffer)->ext2Sig == EXT2_MAGIC_NUMBER, NULL, "EXT2 signature does not match!\n");

    Ext2SuperBlock *sb = (Ext2SuperBlock *)stagingBuffer;

    Ext2FS *fs = vmalloc(sizeof(Ext2FS));
    VFSSuperBlock *vfsSb = vmalloc(sizeof(VFSSuperBlock));

    FCL_memcpy(&fs->superBlock, sb, sizeof(Ext2SuperBlock));
    fs->pUnderlyingDev = bd;
    fs->partitionIdx = partitionId;

    size_t blockGroupDescriptorTableSize = sizeof(Ext2GroupDescriptorEntry) * numBlockGroups(fs);
    size_t blockGroupDescriptorTableNumBlocks = (blockGroupDescriptorTableSize + blockSize(fs) - 1) / blockSize(fs);
    uint32_t blockDeviceGroupDescriptorTableBlockIdx = blockSize(fs) == 1024 ? 2 : 1;
    Ext2GroupDescriptorEntry *blockGroupDescriptorTable = vmalloc(blockGroupDescriptorTableSize);

    CHECK_OR_RETURN_VAL(pFreeMemDescriptor(&stagingBufferDescriptor) == STATUS_OK, NULL, "Failed to free staging buffer\n");

    stagingBufferDescriptor.size = blockSize(fs) * blockGroupDescriptorTableNumBlocks;
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&stagingBufferDescriptor) == STATUS_OK, NULL, "Failed to allocate staging buffer\n");
    CHECK_OR_RETURN_VAL(readExt2BlockBlocking(fs, (uint8_t *)stagingBufferDescriptor.virtualAddr,
        blockDeviceGroupDescriptorTableBlockIdx, blockGroupDescriptorTableNumBlocks) == STATUS_OK, 
        NULL, "Failed to read group descriptor table\n");
    FCL_memcpy(blockGroupDescriptorTable, (uint8_t *)(stagingBufferDescriptor.virtualAddr), blockGroupDescriptorTableSize);
    fs->numBlockGroups = numBlockGroups(fs);
    fs->blockGroupDescriptorTable = blockGroupDescriptorTable;
    

    *vfsSb = (VFSSuperBlock){
        .ops = NULL,
        .underlying = fs,
    };

    VFSInode *inode = allocExt2Inode(vfsSb);
    inode->ops = NULL;

    dumpExt2FS(fs);
    return vfsSb;
}