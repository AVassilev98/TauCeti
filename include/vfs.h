#pragma once
#include "FCL_string.h"
#include "FCL_hashmap_utils.h"
#include "utils.h"
#include "block-device.h"
#include "kalloc.h"

#define VFS_INODE_NAME_MAXSIZE 256

typedef struct VFSSuperBlock {
    void *underlying;
    const struct VFSSuperBlockOpTable *ops;
} VFSSuperBlock;

typedef struct VFSFileSystemType {
    const FCL_StringView *name;
    struct VFSSuperBlock *(*mount) (struct VFSFileSystemType *,
            BlockDevice *device, unsigned, void *data);
    void (*kill_sb) (struct VFSSuperBlock *);
} VFSFileSystemType;

typedef struct VFSSuperBlockOpTable
{
    struct VFSInode *(*allocInode)(struct VFSSuperBlock *sb);
    void (*destroyInode)(struct VFSInode *);
    void (*freeInode)(struct VFSInode *);

    void (*dirtyInode) (struct VFSInode *, int flags);
    int (*writeInode) (struct VFSInode *);
} VFSSuperBlockOpTable;

typedef struct VFSInode {
    void *underlying;
    const struct VFSInodeOpTable *ops;
} VFSInode;

typedef struct VFSDEntryMetadata
{
    struct VFSDEntry *parent;
    FCL_StringView name;
} VFSDEntryMetadata;

typedef struct VFSDEntry {
    struct VFSDEntry *parent;
    FCL_String *name;
    VFSInode *inode;
    size_t refcnt;
} VFSDEntry, *VFSDEntryPtr;

#define S_IFMT      0x00170000  // bitmask for file type
#define S_IFREG     0x0100000   // regular file
#define S_IFDIR     0x0040000   // directory
#define S_IFCHR     0x0020000   // character device
#define S_IFBLK     0x0060000   // block device
#define S_IFIFO     0x0010000   // FIFO (pipe)
#define S_IFLNK     0x0120000   // symbolic link
#define S_IFSOCK    0x0140000   // socket
#define S_IRUSR     0x00400  // owner read
#define S_IWUSR     0x00200  // owner write
#define S_IXUSR     0x00100  // owner execute
#define S_IRGRP     0x00040  // group read
#define S_IWGRP     0x00020  // group write
#define S_IXGRP     0x00010  // group execute
#define S_IROTH     0x00004  // others read
#define S_IWOTH     0x00002  // others write
#define S_IXOTH     0x00001  // others execute

typedef uint64_t umode_t;

typedef struct VFSInodeOpTable
{
    int (*create) (VFSInode *, VFSDEntry *, umode_t, bool);
    VFSDEntry * (*lookup) (VFSInode *, VFSDEntry *, unsigned int);
    int (*link) (VFSDEntry *, VFSInode *, VFSDEntry *);
    int (*unlink) (VFSInode *, VFSDEntry *);
    int (*symlink) (VFSInode *, VFSDEntry *,const char *);
    VFSDEntry *(*mkdir) (VFSInode *, VFSDEntry *, umode_t);
    int (*rmdir) (VFSInode *, VFSDEntry *);
    int (*rename) (VFSInode *, VFSDEntry *,
                       VFSInode *, VFSDEntry *, unsigned int);
    int (*readlink) (VFSDEntry *, char *,int);
    int (*permission) (VFSInode *, int);
    // TODO:
    // int (*mknod) (VFSInode *, VFSDEntry *, umode_t, dev_t);
    // int (*setattr) (VFSDEntry *, struct iattr *);
    // int (*getattr) (const struct path *, struct kstat *, uint32_t, unsigned int);
} VFSInodeOpTable;

typedef struct VFSMountpoint
{
    VFSDEntry *rootDentry;
    VFSSuperBlock *sb;
} VFSMountpoint;

typedef struct VFSFile {
    
} VFSFile;


static inline bool vfsDEntryMetadataEq(VFSDEntryMetadata *dataA, VFSDEntryMetadata *dataB)
{
    return (dataA->parent == dataB->parent) && FCL_StringView_eql(&dataA->name, &dataB->name);
}

static inline uint64_t vfsDEntryMetadataHash(VFSDEntryMetadata *dEntryMetaData)
{
    uint64_t parentHash = FCL_knuth_hash_ptr(dEntryMetaData->parent);
    uint64_t nameHash = FCL_StringView_hash(&dEntryMetaData->name);
    return FCL_knuth_hash_mix(parentHash, nameHash);
}

static inline void vfsDEntryMove(VFSDEntry *dst, const VFSDEntry *src)
{
    FCL_memcpy(dst, src, sizeof(VFSDEntry));
}

static inline void vfsDEntryDestroy(VFSDEntry *entry)
{
    entry->parent->refcnt--;
    FCL_String_destroy(entry->name);
    vfree(entry);
}

static inline bool vfsDEntryEvictable(VFSDEntry *entry) { return entry->refcnt == 0; }

#define FCL_LRU_KEY_TYPE            VFSDEntryMetadata
#define FCL_LRU_VALUE_TYPE          VFSDEntry
#define FCL_LRU_EQUALITY_FUNC       vfsDEntryMetadataEq
#define FCL_LRU_HASH_FUNC           vfsDEntryMetadataHash
#define FCL_LRU_VALUE_MOVE_FUNC     vfsDEntryMove
#define FCL_LRU_VALUE_DESTROY_FUNC  vfsDEntryDestroy
#define FCL_LRU_NODE_EVICTABLE_FUNC vfsDEntryEvictable
#include "FCL_LRU.h"

#define FCL_DLIST_TYPE VFSMountpoint
#include "FCL_dlist.h"
#define FCL_DLIST_TYPE VFSFileSystemType
#include "FCL_dlist.h"

typedef struct VFSContext
{
    FCL_Allocator                      *allocator;
    FCL_VFSFileSystemType_DList         registeredFileSystems;
    FCL_VFSMountpoint_DList             mountPointList;
    FCL_VFSDEntryMetadata_VFSDEntry_LRU dEntryCache;
} VFSContext;

VFSDEntry *createMountDEntry(VFSInode *);