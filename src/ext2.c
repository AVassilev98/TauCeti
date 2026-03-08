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

// Forward declarations for VFS operations
static VFSInode *ext2AllocInode(VFSSuperBlock *sb);
static void ext2FreeInode(VFSInode *inode);
static void ext2DestroyInode(VFSInode *inode);
static int ext2WriteInode(VFSInode *inode);
static void ext2DirtyInode(VFSInode *inode, int flags);

static VFSDEntry *ext2Lookup(VFSInode *dir, VFSDEntry *dentry, unsigned int flags);
static int ext2Create(VFSInode *dir, VFSDEntry *dentry, umode_t mode, bool excl);
static VFSDEntry *ext2Mkdir(VFSInode *dir, VFSDEntry *dentry, umode_t mode);

static ssize_t ext2FileRead(VFSFile *file, char *buf, size_t count, loff_t *pos);
static ssize_t ext2FileWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos);
static int ext2FileOpen(VFSInode *inode, VFSFile *file);
static int ext2FileRelease(VFSInode *inode, VFSFile *file);

static int ext2DirOpen(VFSInode *inode, VFSFile *file);
static int ext2ReadDir(VFSFile *file, void *dirent, filldir_t filldir);

// Forward declarations for helper functions
VFSInode *allocExt2Inode(struct VFSSuperBlock *sb);
TCStatus ext2FillVfsInode(Ext2FS *ext2, Ext2Inode *ext2Inode, uint32_t inodeNum, VFSInode *vfsInode, VFSSuperBlock *sb);
TCStatus readExt2Inodes(Ext2FS *fs, uint32_t *inodes, Ext2Inode *out, size_t inodeCount);
TCStatus readExt2BlockBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks);
static inline size_t blockSize(Ext2FS *fs);
static TCStatus allocateStagingBuffer(Ext2FS *fs, MemoryDescriptor *out, size_t numSectors);

// Operation tables
static const VFSSuperBlockOpTable ext2SuperBlockOps = {
    .allocInode = ext2AllocInode,
    .freeInode = ext2FreeInode,
    .destroyInode = ext2DestroyInode,
    .writeInode = ext2WriteInode,
    .dirtyInode = ext2DirtyInode,
};

static const VFSInodeOpTable ext2InodeOps = {
    .lookup = ext2Lookup,
    .create = ext2Create,
    .mkdir = ext2Mkdir,
    .link = NULL,
    .unlink = NULL,
    .symlink = NULL,
    .rmdir = NULL,
    .rename = NULL,
    .readlink = NULL,
    .permission = NULL,
};

static const VFSFileOpTable ext2FileOps = {
    .read = ext2FileRead,
    .write = ext2FileWrite,
    .llseek = NULL,  // Use default
    .open = ext2FileOpen,
    .release = ext2FileRelease,
    .readdir = NULL,
    .ioctl = NULL,
    .flush = NULL,
    .fsync = NULL,
};

static const VFSFileOpTable ext2DirOps = {
    .read = NULL,
    .write = NULL,
    .llseek = NULL,
    .open = ext2DirOpen,
    .release = ext2FileRelease,
    .readdir = ext2ReadDir,
    .ioctl = NULL,
    .flush = NULL,
    .fsync = NULL,
};

// ====================
// VFS Operation Implementations
// ====================

static VFSInode *ext2AllocInode(VFSSuperBlock *sb)
{
    return allocExt2Inode(sb);
}

static void ext2FreeInode(VFSInode *inode)
{
    if (inode) {
        if (inode->underlying) {
            vfree(inode->underlying);
        }
        vfree(inode);
    }
}

static void ext2DestroyInode(VFSInode *inode)
{
    ext2FreeInode(inode);
}

static int ext2WriteInode(VFSInode *inode)
{
    // TODO: Write inode back to disk
    return 0;
}

static void ext2DirtyInode(VFSInode *inode, int flags)
{
    // TODO: Mark inode as dirty
}

static VFSDEntry *ext2Lookup(VFSInode *dir, VFSDEntry *dentry, unsigned int flags)
{
    // TODO: Implement directory lookup
    // For now, return NULL (not found)
    return NULL;
}

static int ext2Create(VFSInode *dir, VFSDEntry *dentry, umode_t mode, bool excl)
{
    // TODO: Implement file creation
    return -1;
}

static VFSDEntry *ext2Mkdir(VFSInode *dir, VFSDEntry *dentry, umode_t mode)
{
    // TODO: Implement directory creation
    return NULL;
}

static ssize_t ext2FileRead(VFSFile *file, char *buf, size_t count, loff_t *pos)
{
    if (!file || !file->inode || !file->inode->underlying) {
        return -1;
    }

    Ext2Inode *inode = (Ext2Inode *)file->inode->underlying;
    VFSSuperBlock *sb = file->inode->sb;
    Ext2FS *fs = (Ext2FS *)sb->underlying;

    loff_t offset = *pos;
    if (offset >= file->inode->size) {
        return 0; // EOF
    }

    size_t to_read = count;
    if (offset + to_read > file->inode->size) {
        to_read = file->inode->size - offset;
    }

    size_t bytes_read = 0;
    size_t block_size = blockSize(fs);

    MemoryDescriptor stagingBuffer = {};
    if (allocateStagingBuffer(fs, &stagingBuffer, 1) != STATUS_OK) {
        return -1;
    }

    while (bytes_read < to_read) {
        size_t block_idx = (offset + bytes_read) / block_size;
        size_t block_offset = (offset + bytes_read) % block_size;
        size_t chunk_size = block_size - block_offset;

        if (chunk_size > to_read - bytes_read) {
            chunk_size = to_read - bytes_read;
        }

        // Only support direct blocks for now
        if (block_idx >= 12) {
            break;
        }

        if (readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                   inode->blockIdx[block_idx], 1) != STATUS_OK) {
            break;
        }

        FCL_memcpy(buf + bytes_read,
                   (uint8_t *)stagingBuffer.virtualAddr + block_offset,
                   chunk_size);
        bytes_read += chunk_size;
    }

    pFreeMemDescriptor(&stagingBuffer);
    *pos = offset + bytes_read;

    return bytes_read;
}

static ssize_t ext2FileWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos)
{
    // TODO: Implement file writing
    return -1;
}

static int ext2FileOpen(VFSInode *inode, VFSFile *file)
{
    // Nothing special needed for open
    return 0;
}

static int ext2FileRelease(VFSInode *inode, VFSFile *file)
{
    // Nothing special needed for release
    return 0;
}

static int ext2DirOpen(VFSInode *inode, VFSFile *file)
{
    // Nothing special needed for directory open
    return 0;
}

static int ext2ReadDir(VFSFile *file, void *dirent, filldir_t filldir)
{
    // TODO: Implement directory reading
    return -1;
}

static void killExt2FS(struct VFSSuperBlock *sb)
{
    if (sb && sb->underlying) {
        Ext2FS *fs = (Ext2FS *)sb->underlying;
        if (fs->blockGroupDescriptorTable) {
            vfree(fs->blockGroupDescriptorTable);
        }
        vfree(fs);
    }
}

static const FCL_StringView ext2FSFclStr = FCL_STRING_VIEW("EXT2");

struct VFSSuperBlock *mountExt2FS(struct VFSFileSystemType *fsType, BlockDevice *bd, unsigned partitionId, void *data);

struct VFSFileSystemType ext2FileSystemType = {
    .mount = mountExt2FS,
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

TCStatus ext2FillVfsInode(Ext2FS *ext2, Ext2Inode *ext2Inode, uint32_t inodeNum, VFSInode *vfsInode, VFSSuperBlock *sb)
{
    vfsInode->underlying = ext2Inode;
    vfsInode->ops = &ext2InodeOps;
    vfsInode->sb = sb;

    vfsInode->ino = inodeNum;
    vfsInode->mode = ext2Inode->type & (INODE_PERMISSION_MASK | INODE_SPECIAL_MASK);
    vfsInode->uid = ext2Inode->uid;
    vfsInode->gid = ext2Inode->groupId;
    vfsInode->size = ext2Inode->szLower;
    vfsInode->nlink = ext2Inode->numHardLinks;
    vfsInode->rdev = 0;

    vfsInode->atime = ext2Inode->lastAccessedTime;
    vfsInode->mtime = ext2Inode->lastModified;
    vfsInode->ctime = ext2Inode->creationTime;

    // Set appropriate file ops based on type
    if ((ext2Inode->type & INODE_TYPE_MASK) == INODE_TYPE_DIRECTORY) {
        vfsInode->fops = &ext2DirOps;
        vfsInode->mode |= S_IFDIR;
    } else if ((ext2Inode->type & INODE_TYPE_MASK) == INODE_TYPE_REGULAR_FILE) {
        vfsInode->fops = &ext2FileOps;
        vfsInode->mode |= S_IFREG;
    } else {
        vfsInode->fops = &ext2FileOps;
    }

    vfsInode->private_data = NULL;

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
    CHECK_OK_OR_GOTO(status, ext2FillVfsInode(ext2, ext2Inode, freeInodeIdx, vfsInode, sb), cleanup, "Failed to fill VFS Inode");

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

struct VFSSuperBlock *mountExt2FS(struct VFSFileSystemType *fsType, BlockDevice *bd, unsigned partitionId, void *data)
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
        .ops = &ext2SuperBlockOps,
        .underlying = fs,
    };

    // Read root inode (inode 2 in ext2)
    uint32_t rootInodeNum = EXT2_ROOT_INODE_IDX;
    Ext2Inode *rootExt2Inode = vmalloc(sizeof(Ext2Inode));
    CHECK_OR_RETURN_VAL(rootExt2Inode != NULL, NULL, "Failed to allocate root inode\n");

    CHECK_OR_RETURN_VAL(readExt2Inodes(fs, &rootInodeNum, rootExt2Inode, 1) == STATUS_OK,
                        NULL, "Failed to read root inode\n");

    VFSInode *rootInode = vmalloc(sizeof(VFSInode));
    CHECK_OR_RETURN_VAL(rootInode != NULL, NULL, "Failed to allocate root VFS inode\n");

    CHECK_OR_RETURN_VAL(ext2FillVfsInode(fs, rootExt2Inode, rootInodeNum, rootInode, vfsSb) == STATUS_OK,
                        NULL, "Failed to fill root VFS inode\n");

    printf("Ext2 filesystem mounted successfully\n");
    printf("  Root inode: %lu, mode: 0x%lx, size: %lu bytes\n",
           rootInode->ino, rootInode->mode, rootInode->size);

    dumpExt2FS(fs);
    return vfsSb;
}