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
TCStatus writeExt2BlockBlocking(Ext2FS *fs, uint8_t *block, size_t blockIdx, size_t numBlocks);
static inline size_t blockSize(Ext2FS *fs);
static TCStatus allocateStagingBuffer(Ext2FS *fs, MemoryDescriptor *out, size_t numSectors);
static TCStatus writeExt2InodeToDisk(Ext2FS *fs, uint32_t inodeNum, Ext2Inode *inode);
static TCStatus ext2AllocBlock(Ext2FS *fs, uint32_t *outBlockIdx);
static TCStatus ext2AddDirEntry(Ext2FS *fs, Ext2Inode *dirInode, uint32_t dirInodeNum,
                                uint32_t newInodeNum, const char *name, uint8_t nameLen,
                                Ext2DirectoryEntryType type);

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
    if (!inode || !inode->underlying || !inode->sb || !inode->sb->underlying) {
        return -1;
    }

    Ext2Inode *ext2Inode = (Ext2Inode *)inode->underlying;
    Ext2FS *fs = (Ext2FS *)inode->sb->underlying;

    if (writeExt2InodeToDisk(fs, inode->ino, ext2Inode) != STATUS_OK) {
        return -1;
    }

    return 0;
}

static void ext2DirtyInode(VFSInode *inode, int flags)
{
    ext2WriteInode(inode);
}

static VFSDEntry *ext2Lookup(VFSInode *dir, VFSDEntry *dentry, unsigned int flags)
{
    if (!dir || !dir->underlying || !dir->sb || !dentry || !dentry->name) {
        return NULL;
    }

    Ext2Inode *ext2Dir = (Ext2Inode *)dir->underlying;
    Ext2FS *fs = (Ext2FS *)dir->sb->underlying;
    size_t blkSize = blockSize(fs);

    // The name to find is in dentry->name
    const char *searchName = dentry->name->data;
    size_t searchLen = dentry->name->len;

    MemoryDescriptor stagingBuffer = {};
    if (allocateStagingBuffer(fs, &stagingBuffer, 1) != STATUS_OK) {
        return NULL;
    }

    // Iterate through directory blocks (direct blocks only)
    uint32_t numBlocks = (ext2Dir->szLower + blkSize - 1) / blkSize;
    if (numBlocks > 12) { numBlocks = 12; }

    for (uint32_t b = 0; b < numBlocks; b++) {
        if (ext2Dir->blockIdx[b] == 0) { continue; }

        if (readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                   ext2Dir->blockIdx[b], 1) != STATUS_OK) {
            break;
        }

        // Walk directory entries in this block
        uint64_t offset = 0;
        while (offset < blkSize) {
            Ext2DirectoryEntry *dirEnt = (Ext2DirectoryEntry *)(stagingBuffer.virtualAddr + offset);
            if (dirEnt->inode == 0 || dirEnt->size == 0) { break; }

            if (dirEnt->nameLen == searchLen &&
                FCL_memcmp(dirEnt->name, searchName, searchLen)) {
                // Found it - read the inode
                Ext2Inode *ext2Inode = vmalloc(sizeof(Ext2Inode));
                if (!ext2Inode) { goto not_found; }

                if (readExt2Inodes(fs, &dirEnt->inode, ext2Inode, 1) != STATUS_OK) {
                    vfree(ext2Inode);
                    goto not_found;
                }

                VFSInode *vfsInode = vmalloc(sizeof(VFSInode));
                if (!vfsInode) {
                    vfree(ext2Inode);
                    goto not_found;
                }

                if (ext2FillVfsInode(fs, ext2Inode, dirEnt->inode, vfsInode, dir->sb) != STATUS_OK) {
                    vfree(ext2Inode);
                    vfree(vfsInode);
                    goto not_found;
                }

                // Populate the dentry with the found inode
                dentry->inode = vfsInode;
                pFreeMemDescriptor(&stagingBuffer);
                return dentry;
            }

            offset += dirEnt->size;
        }
    }

not_found:
    pFreeMemDescriptor(&stagingBuffer);
    return NULL;
}

static int ext2Create(VFSInode *dir, VFSDEntry *dentry, umode_t mode, bool excl)
{
    if (!dir || !dir->underlying || !dir->sb || !dentry || !dentry->name) {
        return -1;
    }

    Ext2FS *fs = (Ext2FS *)dir->sb->underlying;
    Ext2Inode *dirExt2 = (Ext2Inode *)dir->underlying;

    // Allocate a new inode
    VFSInode *newInode = ext2AllocInode(dir->sb);
    if (!newInode) return -1;

    Ext2Inode *newExt2Inode = (Ext2Inode *)newInode->underlying;

    // Initialize the ext2 inode as a regular file
    FCL_memset(newExt2Inode, 0, sizeof(Ext2Inode));
    newExt2Inode->type = INODE_TYPE_REGULAR_FILE | (mode & (INODE_PERMISSION_MASK | INODE_SPECIAL_MASK));
    newExt2Inode->numHardLinks = 1;

    // Update VFS inode fields
    newInode->mode = S_IFREG | (mode & 0x1FF);
    newInode->size = 0;
    newInode->nlink = 1;
    newInode->fops = &ext2FileOps;
    newInode->ops = &ext2InodeOps;

    // Write new inode to disk
    if (writeExt2InodeToDisk(fs, newInode->ino, newExt2Inode) != STATUS_OK) {
        ext2FreeInode(newInode);
        return -1;
    }

    // Add directory entry in parent
    if (ext2AddDirEntry(fs, dirExt2, dir->ino, newInode->ino,
                        dentry->name->data, dentry->name->len,
                        DIRECTORY_ENTRY_TYPE_REGULAR) != STATUS_OK) {
        ext2FreeInode(newInode);
        return -1;
    }

    dentry->inode = newInode;
    return 0;
}

static VFSDEntry *ext2Mkdir(VFSInode *dir, VFSDEntry *dentry, umode_t mode)
{
    if (!dir || !dir->underlying || !dir->sb || !dentry || !dentry->name) {
        return NULL;
    }

    Ext2FS *fs = (Ext2FS *)dir->sb->underlying;
    Ext2Inode *dirExt2 = (Ext2Inode *)dir->underlying;

    // Allocate a new inode
    VFSInode *newInode = ext2AllocInode(dir->sb);
    if (!newInode) return NULL;

    Ext2Inode *newExt2Inode = (Ext2Inode *)newInode->underlying;

    // Allocate a block for the new directory
    uint32_t newBlockIdx = 0;
    if (ext2AllocBlock(fs, &newBlockIdx) != STATUS_OK) {
        ext2FreeInode(newInode);
        return NULL;
    }

    // Initialize ext2 inode as directory
    size_t blkSize = blockSize(fs);
    FCL_memset(newExt2Inode, 0, sizeof(Ext2Inode));
    newExt2Inode->type = INODE_TYPE_DIRECTORY | (mode & (INODE_PERMISSION_MASK | INODE_SPECIAL_MASK));
    newExt2Inode->numHardLinks = 2; // . and parent's link
    newExt2Inode->blockIdx[0] = newBlockIdx;
    newExt2Inode->szLower = blkSize;
    newExt2Inode->numDiskSectors = blkSize / 512;

    // Update VFS inode
    newInode->mode = S_IFDIR | (mode & 0x1FF);
    newInode->size = blkSize;
    newInode->nlink = 2;
    newInode->fops = &ext2DirOps;
    newInode->ops = &ext2InodeOps;

    // Create . and .. entries in the new directory block
    MemoryDescriptor stagingBuffer = {};
    if (allocateStagingBuffer(fs, &stagingBuffer, 1) != STATUS_OK) {
        ext2FreeInode(newInode);
        return NULL;
    }

    FCL_memset((uint8_t *)stagingBuffer.virtualAddr, 0, blkSize);

    // . entry
    Ext2DirectoryEntry *dotEntry = (Ext2DirectoryEntry *)stagingBuffer.virtualAddr;
    dotEntry->inode = newInode->ino;
    dotEntry->size = 12;
    dotEntry->nameLen = 1;
    dotEntry->type = DIRECTORY_ENTRY_TYPE_DIRECTORY;
    dotEntry->name[0] = '.';

    // .. entry (takes remaining space in block)
    Ext2DirectoryEntry *dotdotEntry = (Ext2DirectoryEntry *)(stagingBuffer.virtualAddr + 12);
    dotdotEntry->inode = dir->ino;
    dotdotEntry->size = blkSize - 12;
    dotdotEntry->nameLen = 2;
    dotdotEntry->type = DIRECTORY_ENTRY_TYPE_DIRECTORY;
    dotdotEntry->name[0] = '.';
    dotdotEntry->name[1] = '.';

    if (writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr, newBlockIdx, 1) != STATUS_OK) {
        pFreeMemDescriptor(&stagingBuffer);
        ext2FreeInode(newInode);
        return NULL;
    }
    pFreeMemDescriptor(&stagingBuffer);

    // Write new inode to disk
    if (writeExt2InodeToDisk(fs, newInode->ino, newExt2Inode) != STATUS_OK) {
        ext2FreeInode(newInode);
        return NULL;
    }

    // Add directory entry in parent
    if (ext2AddDirEntry(fs, dirExt2, dir->ino, newInode->ino,
                        dentry->name->data, dentry->name->len,
                        DIRECTORY_ENTRY_TYPE_DIRECTORY) != STATUS_OK) {
        ext2FreeInode(newInode);
        return NULL;
    }

    // Update parent's hard link count (for .. reference)
    dirExt2->numHardLinks++;
    dir->nlink++;
    writeExt2InodeToDisk(fs, dir->ino, dirExt2);

    dentry->inode = newInode;
    return dentry;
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

    size_t ptrs_per_block = block_size / sizeof(uint32_t);

    // Cached indirect buffers (allocated on demand)
    MemoryDescriptor indirectBuffer   = {};  // single indirect block (blockIdx[12])
    MemoryDescriptor dblIndirBuffer   = {};  // double indirect table (blockIdx[13])
    MemoryDescriptor dblLeafBuffer    = {};  // single indirect leaf under double indirect
    bool indirectLoaded  = false;
    bool dblIndirLoaded  = false;
    bool dblLeafLoaded   = false;
    size_t dblLeafOuter  = (size_t)-1;      // which outer index is in dblLeafBuffer

    while (bytes_read < to_read) {
        size_t block_idx = (offset + bytes_read) / block_size;
        size_t block_offset = (offset + bytes_read) % block_size;
        size_t chunk_size = block_size - block_offset;

        if (chunk_size > to_read - bytes_read) {
            chunk_size = to_read - bytes_read;
        }

        uint32_t physical_block;
        if (block_idx < 12) {
            physical_block = inode->blockIdx[block_idx];
        } else if (block_idx < 12 + ptrs_per_block) {
            // Single indirect block
            if (!indirectLoaded) {
                if (allocateStagingBuffer(fs, &indirectBuffer, 1) != STATUS_OK) break;
                if (readExt2BlockBlocking(fs, (uint8_t *)indirectBuffer.virtualAddr,
                                          inode->blockIdxIndirect, 1) != STATUS_OK) break;
                indirectLoaded = true;
            }
            uint32_t *ptrs = (uint32_t *)indirectBuffer.virtualAddr;
            physical_block = ptrs[block_idx - 12];
        } else if (block_idx < 12 + ptrs_per_block + ptrs_per_block * ptrs_per_block) {
            // Double indirect block
            size_t di_idx    = block_idx - 12 - ptrs_per_block;
            size_t outer_idx = di_idx / ptrs_per_block;
            size_t inner_idx = di_idx % ptrs_per_block;

            // Load the double indirect table once
            if (!dblIndirLoaded) {
                if (allocateStagingBuffer(fs, &dblIndirBuffer, 1) != STATUS_OK) break;
                if (readExt2BlockBlocking(fs, (uint8_t *)dblIndirBuffer.virtualAddr,
                                          inode->blockIdxDoubleIndirect, 1) != STATUS_OK) break;
                dblIndirLoaded = true;
            }

            // Load the leaf indirect block when outer index changes
            if (!dblLeafLoaded || dblLeafOuter != outer_idx) {
                uint32_t *dbl_ptrs = (uint32_t *)dblIndirBuffer.virtualAddr;
                uint32_t leaf_block = dbl_ptrs[outer_idx];
                if (!dblLeafLoaded) {
                    if (allocateStagingBuffer(fs, &dblLeafBuffer, 1) != STATUS_OK) break;
                }
                if (readExt2BlockBlocking(fs, (uint8_t *)dblLeafBuffer.virtualAddr,
                                          leaf_block, 1) != STATUS_OK) break;
                dblLeafLoaded = true;
                dblLeafOuter  = outer_idx;
            }

            uint32_t *leaf_ptrs = (uint32_t *)dblLeafBuffer.virtualAddr;
            physical_block = leaf_ptrs[inner_idx];
        } else {
            // Triple indirect not supported
            break;
        }

        if (readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                   physical_block, 1) != STATUS_OK) {
            break;
        }

        FCL_memcpy(buf + bytes_read,
                   (uint8_t *)stagingBuffer.virtualAddr + block_offset,
                   chunk_size);
        bytes_read += chunk_size;
    }

    if (indirectLoaded)  pFreeMemDescriptor(&indirectBuffer);
    if (dblIndirLoaded)  pFreeMemDescriptor(&dblIndirBuffer);
    if (dblLeafLoaded)   pFreeMemDescriptor(&dblLeafBuffer);
    pFreeMemDescriptor(&stagingBuffer);
    *pos = offset + bytes_read;

    return bytes_read;
}

static ssize_t ext2FileWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos)
{
    if (!file || !file->inode || !file->inode->underlying) {
        return -1;
    }

    Ext2Inode *inode = (Ext2Inode *)file->inode->underlying;
    VFSSuperBlock *sb = file->inode->sb;
    Ext2FS *fs = (Ext2FS *)sb->underlying;
    size_t blkSize = blockSize(fs);

    loff_t offset = *pos;
    size_t bytesWritten = 0;

    MemoryDescriptor stagingBuffer = {};
    if (allocateStagingBuffer(fs, &stagingBuffer, 1) != STATUS_OK) {
        return -1;
    }

    while (bytesWritten < count) {
        size_t blockIdx = (offset + bytesWritten) / blkSize;
        size_t blockOffset = (offset + bytesWritten) % blkSize;
        size_t chunkSize = blkSize - blockOffset;

        if (chunkSize > count - bytesWritten) {
            chunkSize = count - bytesWritten;
        }

        // Only support direct blocks
        if (blockIdx >= 12) break;

        // Allocate block if needed
        if (inode->blockIdx[blockIdx] == 0) {
            uint32_t newBlock = 0;
            if (ext2AllocBlock(fs, &newBlock) != STATUS_OK) break;
            inode->blockIdx[blockIdx] = newBlock;

            // Zero the new block
            FCL_memset((uint8_t *)stagingBuffer.virtualAddr, 0, blkSize);
            if (writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr, newBlock, 1) != STATUS_OK) break;
        }

        // Read existing block if partial write
        if (blockOffset > 0 || chunkSize < blkSize) {
            if (readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                       inode->blockIdx[blockIdx], 1) != STATUS_OK) break;
        }

        // Copy data into staging buffer and write back
        FCL_memcpy((uint8_t *)stagingBuffer.virtualAddr + blockOffset, buf + bytesWritten, chunkSize);

        if (writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                    inode->blockIdx[blockIdx], 1) != STATUS_OK) break;

        bytesWritten += chunkSize;
    }

    pFreeMemDescriptor(&stagingBuffer);
    *pos = offset + bytesWritten;

    // Update file size if we wrote past the end
    if ((uint64_t)*pos > file->inode->size) {
        file->inode->size = *pos;
        inode->szLower = *pos;
        inode->numDiskSectors = ((*pos + blkSize - 1) / blkSize) * (blkSize / 512);
    }

    // Persist inode to disk
    writeExt2InodeToDisk(fs, file->inode->ino, inode);

    return bytesWritten;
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
    if (!file || !file->inode || !file->inode->underlying) {
        return -1;
    }

    Ext2Inode *dirInode = (Ext2Inode *)file->inode->underlying;
    Ext2FS *fs = (Ext2FS *)file->inode->sb->underlying;
    size_t blkSize = blockSize(fs);

    MemoryDescriptor stagingBuffer = {};
    if (allocateStagingBuffer(fs, &stagingBuffer, 1) != STATUS_OK) {
        return -1;
    }

    uint32_t numBlocks = (dirInode->szLower + blkSize - 1) / blkSize;
    if (numBlocks > 12) numBlocks = 12;

    loff_t currentPos = 0;

    for (uint32_t b = 0; b < numBlocks; b++) {
        if (dirInode->blockIdx[b] == 0) continue;

        if (readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                   dirInode->blockIdx[b], 1) != STATUS_OK) break;

        uint64_t offset = 0;
        while (offset < blkSize) {
            Ext2DirectoryEntry *ent = (Ext2DirectoryEntry *)(stagingBuffer.virtualAddr + offset);
            if (ent->size == 0) break;

            if (ent->inode != 0 && currentPos >= file->position) {
                if (filldir(dirent, ent->name, ent->nameLen, currentPos,
                            ent->inode, ent->type) != 0) {
                    file->position = currentPos;
                    pFreeMemDescriptor(&stagingBuffer);
                    return 0;
                }
            }

            if (ent->inode != 0) {
                currentPos++;
            }
            offset += ent->size;
        }
    }

    file->position = currentPos;
    pFreeMemDescriptor(&stagingBuffer);
    return 0;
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

static TCStatus writeExt2InodeToDisk(Ext2FS *fs, uint32_t inodeNum, Ext2Inode *inode)
{
    MemoryDescriptor stagingBuffer = {};
    CHECK_OK_OR_RETURN(allocateStagingBuffer(fs, &stagingBuffer, 1), "Failed to allocate staging buffer\n");

    uint32_t blockGroupIdx = (inodeNum - 1) / fs->superBlock.numInodesPerGroup;
    uint32_t inodeIdxInBlockGroup = (inodeNum - 1) % fs->superBlock.numInodesPerGroup;
    uint32_t inodeByteOffset = inodeIdxInBlockGroup * fs->superBlock.inodeSize;
    size_t blkSize = blockSize(fs);
    uint32_t inodeBlockIdxInGroup = inodeByteOffset / blkSize;
    uint32_t inodeByteOffsetInBlock = inodeByteOffset % blkSize;

    uint32_t inodeTableStart = fs->blockGroupDescriptorTable[blockGroupIdx].inodeTableBlockIdx;

    // Read the block containing this inode
    CHECK_OK_OR_RETURN(readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                       inodeTableStart + inodeBlockIdxInGroup, 1),
                       "Failed to read inode block\n");

    // Overwrite the inode data in place
    FCL_memcpy((uint8_t *)(stagingBuffer.virtualAddr + inodeByteOffsetInBlock), inode, sizeof(Ext2Inode));

    // Write the block back
    CHECK_OK_OR_RETURN(writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                       inodeTableStart + inodeBlockIdxInGroup, 1),
                       "Failed to write inode block\n");

    pFreeMemDescriptor(&stagingBuffer);
    return STATUS_OK;
}

static TCStatus ext2AllocBlock(Ext2FS *fs, uint32_t *outBlockIdx)
{
    MemoryDescriptor stagingBuffer = {};
    CHECK_OK_OR_RETURN(allocateStagingBuffer(fs, &stagingBuffer, 1), "Failed to allocate staging buffer\n");

    FCL_BitVector bv = {};
    FCL_bitvector_init_intrusive(NULL, &bv, (uint64_t *)stagingBuffer.virtualAddr,
                                 blockSize(fs) * FCL_NUM_BITS(uint64_t));

    for (uint32_t bg = 0; bg < fs->numBlockGroups; bg++) {
        Ext2GroupDescriptorEntry *entry = &fs->blockGroupDescriptorTable[bg];
        if (entry->numUnallocatedBlocks == 0) continue;

        readExt2BlockBlocking(fs, (uint8_t *)bv.bits, entry->blockUsageBitmapIdx, 1);

        size_t freeIdx = 0;
        if (FCL_bitvector_get_next_cleared(&bv, 0, &freeIdx) == FCL_OK) {
            FCL_bitvector_set(&bv, freeIdx, true);
            writeExt2BlockBlocking(fs, (uint8_t *)bv.bits, entry->blockUsageBitmapIdx, 1);
            entry->numUnallocatedBlocks--;
            fs->superBlock.unallocatedBlocks--;

            *outBlockIdx = fs->superBlock.superBlockIdx + bg * fs->superBlock.numBlocksPerGroup + freeIdx;

            FCL_bitvector_destroy_intrusive(&bv);
            pFreeMemDescriptor(&stagingBuffer);
            return STATUS_OK;
        }
    }

    FCL_bitvector_destroy_intrusive(&bv);
    pFreeMemDescriptor(&stagingBuffer);
    return STATUS_NOT_FOUND;
}

static TCStatus ext2AddDirEntry(Ext2FS *fs, Ext2Inode *dirInode, uint32_t dirInodeNum,
                                uint32_t newInodeNum, const char *name, uint8_t nameLen,
                                Ext2DirectoryEntryType type)
{
    size_t blkSize = blockSize(fs);
    uint16_t newEntrySize = ((sizeof(Ext2DirectoryEntry) + nameLen + 3) / 4) * 4;

    MemoryDescriptor stagingBuffer = {};
    CHECK_OK_OR_RETURN(allocateStagingBuffer(fs, &stagingBuffer, 1), "Failed to allocate staging buffer\n");

    // Search existing directory blocks for space
    uint32_t numBlocks = (dirInode->szLower + blkSize - 1) / blkSize;
    if (numBlocks > 12) numBlocks = 12;

    for (uint32_t b = 0; b < numBlocks; b++) {
        if (dirInode->blockIdx[b] == 0) continue;

        CHECK_OK_OR_RETURN(readExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                           dirInode->blockIdx[b], 1), "Failed to read dir block\n");

        uint64_t offset = 0;
        while (offset < blkSize) {
            Ext2DirectoryEntry *ent = (Ext2DirectoryEntry *)(stagingBuffer.virtualAddr + offset);
            if (ent->size == 0) break;

            // Calculate actual size needed by this existing entry
            uint16_t actualSize = ((sizeof(Ext2DirectoryEntry) + ent->nameLen + 3) / 4) * 4;
            uint16_t freeSpace = ent->size - actualSize;

            if (freeSpace >= newEntrySize) {
                // Split this entry: shrink existing, insert new after it
                uint16_t oldSize = ent->size;
                ent->size = actualSize;

                Ext2DirectoryEntry *newEnt = (Ext2DirectoryEntry *)(stagingBuffer.virtualAddr + offset + actualSize);
                newEnt->inode = newInodeNum;
                newEnt->size = oldSize - actualSize;
                newEnt->nameLen = nameLen;
                newEnt->type = type;
                FCL_memcpy(newEnt->name, name, nameLen);

                CHECK_OK_OR_RETURN(writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                                   dirInode->blockIdx[b], 1), "Failed to write dir block\n");

                pFreeMemDescriptor(&stagingBuffer);
                return STATUS_OK;
            }

            offset += ent->size;
        }
    }

    // No space in existing blocks - allocate a new one
    if (numBlocks >= 12) {
        pFreeMemDescriptor(&stagingBuffer);
        return STATUS_UNSUPPORTED;
    }

    uint32_t newBlockIdx = 0;
    TCStatus allocStatus = ext2AllocBlock(fs, &newBlockIdx);
    if (allocStatus != STATUS_OK) {
        pFreeMemDescriptor(&stagingBuffer);
        return allocStatus;
    }

    // Zero the new block and write the single entry
    FCL_memset((uint8_t *)stagingBuffer.virtualAddr, 0, blkSize);

    Ext2DirectoryEntry *newEnt = (Ext2DirectoryEntry *)stagingBuffer.virtualAddr;
    newEnt->inode = newInodeNum;
    newEnt->size = blkSize;
    newEnt->nameLen = nameLen;
    newEnt->type = type;
    FCL_memcpy(newEnt->name, name, nameLen);

    CHECK_OK_OR_RETURN(writeExt2BlockBlocking(fs, (uint8_t *)stagingBuffer.virtualAddr,
                       newBlockIdx, 1), "Failed to write new dir block\n");

    dirInode->blockIdx[numBlocks] = newBlockIdx;
    dirInode->szLower += blkSize;
    dirInode->numDiskSectors += blkSize / 512;

    // Persist parent directory inode
    CHECK_OK_OR_RETURN(writeExt2InodeToDisk(fs, dirInodeNum, dirInode), "Failed to write dir inode\n");

    pFreeMemDescriptor(&stagingBuffer);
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
        .rootDentry = NULL,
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

    // Create root dentry and attach to superblock
    VFSDEntry *rootDentry = createMountDEntry(rootInode);
    CHECK_OR_RETURN_VAL(rootDentry != NULL, NULL, "Failed to create root dentry\n");
    vfsSb->rootDentry = rootDentry;

    printf("Ext2 filesystem mounted successfully\n");
    printf("  Root inode: %lu, mode: 0x%lx, size: %lu bytes\n",
           rootInode->ino, rootInode->mode, rootInode->size);

    return vfsSb;
}