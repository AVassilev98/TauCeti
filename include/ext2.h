#pragma once

#include "block-device.h"
#include "FCL_string.h"
#include "vfs.h"

typedef struct Ext2SuperBlock
{
    uint32_t numInodes;
    uint32_t numBlocks;
    uint32_t suBlocks;
    uint32_t unallocatedBlocks;
    uint32_t unallocatedInodes;
    uint32_t superBlockIdx;
    uint32_t log2BlockSz;
    uint32_t log2FragSz;
    uint32_t numBlocksPerGroup;
    uint32_t numFragmentsPerGroup;
    uint32_t numInodesPerGroup;
    uint32_t lastMountTimestamp;
    uint32_t lastWriteTimestamp;
    uint16_t numMountsSinceFsck;
    uint16_t maxMountsBeforeFsck;
    uint16_t ext2Sig;
    uint16_t fsState;
    uint16_t errorAction;
    uint16_t minorVersion;
    uint32_t fsckTimestamp;
    uint32_t forcedFsckInterval;
    uint32_t osID;
    uint32_t majorVersion;
    uint16_t reservedBlockUserId;
    uint16_t reservedBlockGroupId;
    uint32_t nonReservedInodeIdx;
    uint16_t inodeSize;
    uint16_t blockGroupIdx;
    uint32_t optionalFeatures;
    uint32_t requiredFeatures;
    uint32_t filesystemId[4];
    char     volumeName[16];
    char     lastMountPath[64];
    uint32_t compressionAlgo;
    uint8_t  numBlocksToPreallocFile;
    uint8_t  numBlocksToPreallocDir;
    uint16_t unused;
    uint32_t journalId[4];
    uint32_t journalInode;
    uint32_t journalDev;
    uint32_t orphanNodeHeadIdx;
    uint32_t padding[6];
} Ext2SuperBlock;

typedef struct Ext2GroupDescriptorEntry
{
    uint32_t blockUsageBitmapIdx;
    uint32_t inodeUsageBitmapIdx;
    uint32_t inodeTableBlockIdx;
    uint16_t numUnallocatedBlocks;
    uint16_t numUnallocatedInodes;
    uint16_t numDirectories;
    uint16_t unused[7];
} Ext2GroupDescriptorEntry;


typedef enum Ext2DirectoryEntryType : uint8_t
{
    DIRECTORY_ENTRY_TYPE_UNKNOWN,
    DIRECTORY_ENTRY_TYPE_REGULAR,
    DIRECTORY_ENTRY_TYPE_DIRECTORY,
    DIRECTORY_ENTRY_TYPE_CHAR_DEVICE,
    DIRECTORY_ENTRY_TYPE_BLOCK_DEVICE,
    DIRECTORY_ENTRY_TYPE_FIFO,
    DIRECTORY_ENTRY_TYPE_SOCKET,
    DIRECTORY_ENTRY_TYPE_SYMLINK,
} Ext2DirectoryEntryType;

typedef struct Ext2DirectoryEntry
{
    uint32_t inode;
    uint16_t size;
    uint8_t  nameLen;
    Ext2DirectoryEntryType  type;
    char     name[];
} Ext2DirectoryEntry;

#define INODE_PERMISSION_MASK   0x01FF
#define INODE_SPECIAL_MASK      0x0E00
#define INODE_TYPE_MASK         0xF000

typedef enum Ext2InodeTypeBitMask : uint16_t
{
    INODE_PERMISSION_OTHER_EXECUTE  = 0x001,
    INODE_PERMISSION_OTHER_WRITE    = 0x002,
    INODE_PERMISSION_OTHER_READ     = 0x004,
    INODE_PERMISSION_GROUP_EXECUTE  = 0x008,
    INODE_PERMISSION_GROUP_WRITE    = 0x010,
    INODE_PERMISSION_GROUP_READ     = 0x020,
    INODE_PERMISSION_USER_EXECUTE   = 0x040,
    INODE_PERMISSION_USER_WRITE     = 0x080,
    INODE_PERMISSION_USER_READ      = 0x100,

    INODE_STICKY_BIT                = 0x200,
    INODE_SET_GROUP_ID              = 0x400,
    INODE_SET_USER_ID               = 0x800,

    INODE_TYPE_FIFO                 = 0x1000,
    INODE_TYPE_CHAR_DEVICE          = 0x2000,
    INODE_TYPE_DIRECTORY            = 0x4000,
    INODE_TYPE_BLOCK_DEVICE         = 0x6000,
    INODE_TYPE_REGULAR_FILE         = 0x8000,
    INODE_TYPE_SYMBOLIC_LINK        = 0xA000,
    INODE_TYPE_UNIX_SOCKET          = 0xC000,
} Ext2InodeTypeBitMask;


typedef struct Ext2Inode
{
    Ext2InodeTypeBitMask type;
    uint16_t uid;
    uint32_t szLower;
    uint32_t lastAccessedTime;
    uint32_t creationTime;
    uint32_t lastModified;
    uint32_t deletionTime;
    uint16_t groupId;
    uint16_t numHardLinks;
    uint32_t numDiskSectors;
    uint32_t flags;
    uint32_t OsVal;
    uint32_t blockIdx[12];
    uint32_t blockIdxIndirect;
    uint32_t blockIdxDoubleIndirect;
    uint32_t blockIdxTripleIndirect;
    uint32_t generation;
    uint32_t reserved[2];
    uint32_t blockAddress;
    uint32_t OsVal2[3];
} Ext2Inode;

typedef struct Ext2FS
{
    BlockDevice *pUnderlyingDev;
    uint8_t partitionIdx;
    Ext2SuperBlock superBlock;
    Ext2GroupDescriptorEntry *blockGroupDescriptorTable;
    uint32_t numBlockGroups;
} Ext2FS;


#define MAX_FILESYSTEMS 16;
struct VFSSuperBlock *mountExt2FS(struct VFSFileSystemType *fsType, BlockDevice *bd, unsigned partitionId, void *data);

TCStatus dumpExt2FS(Ext2FS *fs);
TCStatus readExt2Inodes(Ext2FS *fs, uint32_t *inodes, Ext2Inode *out, size_t inodeCount);
TCStatus ext2FillVfsInode(Ext2FS *ext2, Ext2Inode *ext2Inode, uint32_t inodeNum, VFSInode *vfsInode, VFSSuperBlock *sb);

extern struct VFSFileSystemType ext2FileSystemType;