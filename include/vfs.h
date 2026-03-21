#pragma once
#include "FCL_string.h"
#include "FCL_hashmap_utils.h"
#include "utils.h"
#include "block-device.h"
#include "kalloc.h"

#define VFS_INODE_NAME_MAXSIZE 256

// Type definitions
typedef int64_t loff_t;
typedef int64_t ssize_t;
typedef uint32_t fmode_t;
typedef uint64_t umode_t;
typedef uint32_t mode_t;
typedef uint32_t uid_t;
typedef uint32_t gid_t;
typedef uint32_t dev_t;

// File mode flags
#define FMODE_READ      0x1
#define FMODE_WRITE     0x2
#define FMODE_EXEC      0x4

// File flags (for open)
#define O_RDONLY        0x0000
#define O_WRONLY        0x0001
#define O_RDWR          0x0002
#define O_CREAT         0x0100
#define O_EXCL          0x0200
#define O_TRUNC         0x0400
#define O_APPEND        0x0800
#define O_NONBLOCK      0x1000
#define O_DIRECTORY     0x10000

// Seek whence values
#define SEEK_SET        0
#define SEEK_CUR        1
#define SEEK_END        2

// File descriptor flags
#define FD_CLOEXEC      1

// Maximum open files per process
#define VFS_MAX_OPEN_FILES 1024

// stat structure for file metadata
struct stat {
    dev_t     st_dev;     // Device ID
    uint64_t  st_ino;     // Inode number
    mode_t    st_mode;    // File type and mode
    uint32_t  st_nlink;   // Number of hard links
    uid_t     st_uid;     // User ID of owner
    gid_t     st_gid;     // Group ID of owner
    dev_t     st_rdev;    // Device ID (if special file)
    uint64_t  st_size;    // Total size in bytes
    uint64_t  st_atime;   // Last access time
    uint64_t  st_mtime;   // Last modification time
    uint64_t  st_ctime;   // Last status change time
    uint64_t  st_blksize; // Block size for filesystem I/O
    uint64_t  st_blocks;  // Number of 512B blocks allocated
};

typedef struct VFSSuperBlockOpTable VFSSuperBlockOpTable;
typedef struct BlockDevice BlockDevice;
typedef struct VFSSuperBlock VFSSuperBlock;
typedef struct VFSInode VFSInode;
typedef struct VFSDEntryMetadata VFSDEntryMetadata;
typedef struct VFSDEntry VFSDEntry;

typedef struct VFSSuperBlock {
    void *underlying;
    const struct VFSSuperBlockOpTable *ops;
    struct VFSDEntry *rootDentry;           // Root dentry for this filesystem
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
    void *underlying;                   // Filesystem-specific inode data
    const struct VFSInodeOpTable *ops;  // Inode operations
    const struct VFSFileOpTable *fops;  // Default file operations

    // Inode metadata
    unsigned long ino;                  // Inode number
    umode_t mode;                       // File type and permissions
    uid_t uid;                          // Owner user ID
    gid_t gid;                          // Owner group ID
    uint64_t size;                      // File size in bytes
    unsigned int nlink;                 // Hard link count
    dev_t rdev;                         // Device number (for special files)

    // Timestamps (seconds since epoch)
    uint64_t atime;                     // Last access time
    uint64_t mtime;                     // Last modification time
    uint64_t ctime;                     // Last status change time

    VFSSuperBlock *sb;                  // Associated superblock
    void *private_data;                 // Filesystem-specific private data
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
    char target[256];   // absolute path where this fs is mounted (e.g. "/" or "/dev")
} VFSMountpoint;

// Forward declarations for VFSFile operations
typedef int (*filldir_t)(void *, const char *, int, loff_t, uint64_t, unsigned);
struct VFSFile;

typedef struct VFSFileOpTable {
    // Basic I/O
    ssize_t (*read)(struct VFSFile *, char *buf, size_t count, loff_t *pos);
    ssize_t (*write)(struct VFSFile *, const char *buf, size_t count, loff_t *pos);

    // Directory operations
    int (*readdir)(struct VFSFile *, void *dirent, filldir_t filldir);

    // File positioning
    loff_t (*llseek)(struct VFSFile *, loff_t offset, int whence);

    // Control operations
    int (*ioctl)(struct VFSFile *, unsigned int cmd, unsigned long arg);
    int (*open)(VFSInode *, struct VFSFile *);
    int (*release)(VFSInode *, struct VFSFile *);
    int (*flush)(struct VFSFile *, void *id);
    int (*fsync)(struct VFSFile *, VFSDEntry *, int datasync);
} VFSFileOpTable;

typedef struct VFSFile {
    VFSDEntry *dentry;              // Associated directory entry
    VFSInode *inode;                // Cached inode pointer
    const VFSFileOpTable *ops;      // File operations

    loff_t position;                // Current file position
    unsigned int flags;             // O_RDONLY, O_WRONLY, O_RDWR, etc.
    fmode_t mode;                   // FMODE_READ, FMODE_WRITE

    void *private_data;             // Filesystem-specific data
    unsigned int refcount;          // Reference count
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

// File descriptor structures
typedef struct VFSFileDescriptor {
    VFSFile *file;
    int flags;              // FD_CLOEXEC, etc.
} VFSFileDescriptor;

typedef struct VFSFileDescriptorTable {
    VFSFileDescriptor **fds;
    size_t max_fds;
    size_t next_fd;
} VFSFileDescriptorTable;

// Path structure for path resolution
typedef struct VFSPath {
    VFSDEntry *dentry;
    VFSMountpoint *mnt;
} VFSPath;

// ====================
// VFS Core API
// ====================

// Context management
VFSContext *getVFSContext(void);
TCStatus initializeVFSContext(FCL_Allocator *allocator);

// Filesystem registration
TCStatus registerFS(VFSContext *context, VFSFileSystemType *fileSystemType);

// Mount/unmount operations
TCStatus vfsMount(const char *source, const char *target, const char *fstype,
                  unsigned long mountflags, void *data);
TCStatus vfsUmount(const char *target, int flags);

// DEntry operations
VFSDEntry *createMountDEntry(VFSInode *);
VFSDEntry *vfsDEntryLookup(VFSDEntry *parent, const char *name);
void vfsDEntryGet(VFSDEntry *dentry);
void vfsDEntryPut(VFSDEntry *dentry);

// Inode operations
VFSInode *vfsInodeAlloc(VFSSuperBlock *sb);
void vfsInodeFree(VFSInode *inode);
TCStatus vfsInodeInit(VFSInode *inode, VFSSuperBlock *sb, umode_t mode);

// Path resolution
TCStatus vfsPathLookup(const char *pathname, unsigned int flags, VFSPath *result);
TCStatus vfsPathWalk(const char *pathname, VFSDEntry *root, VFSDEntry **result);

// File operations
VFSFile *vfsFileAlloc(void);
void vfsFileFree(VFSFile *file);
TCStatus vfsFileOpen(VFSFile *file, VFSDEntry *dentry, unsigned int flags);
TCStatus vfsFileClose(VFSFile *file);

// ====================
// System Call Interface
// ====================

// File descriptor operations
TCStatus vfsFdTableInit(VFSFileDescriptorTable *table);
void vfsFdTableDestroy(VFSFileDescriptorTable *table);
int vfsFdAlloc(VFSFileDescriptorTable *table, VFSFile *file, int flags);
VFSFile *vfsFdGetFile(VFSFileDescriptorTable *table, int fd);
TCStatus vfsFdClose(VFSFileDescriptorTable *table, int fd);

// POSIX-like system calls
int vfsOpen(const char *pathname, int flags, mode_t mode);
ssize_t vfsRead(int fd, void *buf, size_t count);
ssize_t vfsWrite(int fd, const void *buf, size_t count);
int vfsClose(int fd);
loff_t vfsLseek(int fd, loff_t offset, int whence);
int vfsIoctl(int fd, unsigned int cmd, unsigned long arg);

// Directory operations
int vfsMkdir(const char *pathname, mode_t mode);
int vfsRmdir(const char *pathname);
int vfsReaddir(int fd, void *dirent, filldir_t filldir);

// File metadata operations
int vfsStat(const char *pathname, struct stat *statbuf);
int vfsFstat(int fd, struct stat *statbuf);

// Link operations
int vfsLink(const char *oldpath, const char *newpath);
int vfsUnlink(const char *pathname);
int vfsSymlink(const char *target, const char *linkpath);
int vfsReadlink(const char *pathname, char *buf, size_t bufsiz);
int vfsRename(const char *oldpath, const char *newpath);

// Utility functions
TCStatus vfsSync(void);
TCStatus vfsSyncFS(VFSSuperBlock *sb);