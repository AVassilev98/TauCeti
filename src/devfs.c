#include "devfs.h"
#include "vfs.h"
#include "kalloc.h"
#include "utils.h"
#include "mmu.h"
#include "virtio.h"
#include "FCL_string.h"
#include "FCL_memory.h"
#include "scheduler.h"

#define DEVFS_MAX_DEVICES 64

typedef struct {
    bool              active;
    char              name[VFS_INODE_NAME_MAXSIZE];
    size_t            namelen;
    umode_t           mode;
    unsigned long     ino;
    const VFSFileOpTable *fops;
} DevFSEntry;

typedef struct {
    DevFSEntry    entries[DEVFS_MAX_DEVICES];
    size_t        numEntries;
    unsigned long nextIno;
} DevFSSuperBlock;

static DevFSSuperBlock *s_devfsSB = NULL;
static VFSSuperBlock   *s_vfsSB  = NULL;

static ssize_t devNullRead(VFSFile *file, char *buf, size_t count, loff_t *pos)
{
    (void)file; (void)buf; (void)count; (void)pos;
    return 0;
}

static ssize_t devNullWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos)
{
    (void)file; (void)buf;
    *pos += (loff_t)count;
    return (ssize_t)count;
}

static const VFSFileOpTable devNullOps = {
    .read  = devNullRead,
    .write = devNullWrite,
};

static ssize_t devZeroRead(VFSFile *file, char *buf, size_t count, loff_t *pos)
{
    (void)file;
    FCL_memset(buf, 0, count);
    *pos += (loff_t)count;
    return (ssize_t)count;
}

static ssize_t devZeroWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos)
{
    (void)file; (void)buf;
    *pos += (loff_t)count;
    return (ssize_t)count;
}

static const VFSFileOpTable devZeroOps = {
    .read  = devZeroRead,
    .write = devZeroWrite,
};

static VFSInode *devfsAllocInode(VFSSuperBlock *sb)
{
    VFSInode *inode = vmalloc(sizeof(VFSInode));
    if (!inode) { return NULL; }
    FCL_memset(inode, 0, sizeof(VFSInode));
    inode->sb = sb;
    return inode;
}

static void devfsFreeInode(VFSInode *inode)
{
    if (inode) { vfree(inode); }
}

static const VFSSuperBlockOpTable devfsSBOps = {
    .allocInode   = devfsAllocInode,
    .freeInode    = devfsFreeInode,
    .destroyInode = NULL,
    .writeInode   = NULL,
    .dirtyInode   = NULL,
};


static VFSDEntry *devfsLookup(VFSInode *dir, VFSDEntry *dentry, unsigned int flags)
{
    (void)dir; (void)flags;

    if (!s_devfsSB || !dentry || !dentry->name) { return NULL; }

    const char *searchName = dentry->name->data;
    size_t      searchLen  = dentry->name->len;

    for (size_t i = 0; i < s_devfsSB->numEntries; i++) {
        DevFSEntry *e = &s_devfsSB->entries[i];
        if (!e->active) { continue; }
        if (e->namelen != searchLen) { continue; }
        if (!FCL_memcmp(e->name, searchName, searchLen)) { continue; }

        VFSInode *inode = devfsAllocInode(s_vfsSB);
        if (!inode) { return NULL; }

        inode->ino   = e->ino;
        inode->mode  = e->mode;
        inode->nlink = 1;
        inode->ops   = NULL;
        inode->fops  = e->fops;

        dentry->inode = inode;
        return dentry;
    }

    return NULL;
}

static const VFSInodeOpTable devfsDirInodeOps = {
    .lookup     = devfsLookup,
    .create     = NULL,
    .mkdir      = NULL,
    .link       = NULL,
    .unlink     = NULL,
    .symlink    = NULL,
    .rmdir      = NULL,
    .rename     = NULL,
    .readlink   = NULL,
    .permission = NULL,
};

static int devfsDirOpen(VFSInode *inode, VFSFile *file)
{
    (void)inode; (void)file;
    return 0;
}

static int devfsReadDir(VFSFile *file, void *dirent, filldir_t filldir)
{
    if (!s_devfsSB) { return -1; }

    for (size_t i = (size_t)file->position; i < s_devfsSB->numEntries; i++) {
        DevFSEntry *e = &s_devfsSB->entries[i];
        if (!e->active) { continue; }

        int err = filldir(dirent, e->name, (int)e->namelen,
                          (loff_t)i, e->ino, (unsigned)(e->mode >> 12));
        if (err) {
            file->position = (loff_t)i;
            return 0;
        }
    }

    file->position = (loff_t)s_devfsSB->numEntries;
    return 0;
}

static const VFSFileOpTable devfsDirOps = {
    .open    = devfsDirOpen,
    .readdir = devfsReadDir,
    .read    = NULL,
    .write   = NULL,
    .llseek  = NULL,
    .ioctl   = NULL,
    .release = NULL,
    .flush   = NULL,
    .fsync   = NULL,
};

TCStatus devfsRegisterDevice(const char *name, umode_t mode, const VFSFileOpTable *fops)
{
    CHECK_OR_RETURN_VAL(s_devfsSB != NULL, STATUS_INVALID_STATE,
                        "devfs not mounted\n");
    CHECK_OR_RETURN_VAL(s_devfsSB->numEntries < DEVFS_MAX_DEVICES,
                        STATUS_RESOURCE_UNAVAILABLE, "devfs: device table full\n");
    CHECK_OR_RETURN_VAL(name != NULL, STATUS_INVALID_ARG, "devfs: name is NULL\n");

    size_t len = FCL_strlen(name);
    CHECK_OR_RETURN_VAL(len < VFS_INODE_NAME_MAXSIZE, STATUS_INVALID_ARG,
                        "devfs: device name too long\n");

    DevFSEntry *e = &s_devfsSB->entries[s_devfsSB->numEntries];
    e->active  = true;
    e->namelen = len;
    FCL_memcpy(e->name, name, len);
    e->name[len] = '\0';
    e->mode  = mode;
    e->ino   = s_devfsSB->nextIno++;
    e->fops  = fops;
    s_devfsSB->numEntries++;

    printf("devfs: registered /dev/%s\n", e->name);
    return STATUS_OK;
}

VFSSuperBlock *mountDevFS(void)
{
    DevFSSuperBlock *devSB = vmalloc(sizeof(DevFSSuperBlock));
    CHECK_OR_RETURN_VAL(devSB != NULL, NULL,
                        "devfs: failed to allocate superblock\n");
    FCL_memset(devSB, 0, sizeof(DevFSSuperBlock));
    devSB->nextIno = 2; // inode 1 is reserved for the root directory

    VFSSuperBlock *vfsSB = vmalloc(sizeof(VFSSuperBlock));
    CHECK_OR_RETURN_VAL(vfsSB != NULL, NULL,
                        "devfs: failed to allocate VFS superblock\n");

    *vfsSB = (VFSSuperBlock){
        .ops        = &devfsSBOps,
        .underlying = devSB,
        .rootDentry = NULL,
    };

    // Root inode – a directory
    VFSInode *rootInode = devfsAllocInode(vfsSB);
    CHECK_OR_RETURN_VAL(rootInode != NULL, NULL,
                        "devfs: failed to allocate root inode\n");
    rootInode->ino   = 1;
    rootInode->mode  = S_IFDIR | S_IRUSR | S_IXUSR |
                               S_IRGRP | S_IXGRP |
                               S_IROTH | S_IXOTH;
    rootInode->nlink = 2;
    rootInode->ops   = &devfsDirInodeOps;
    rootInode->fops  = &devfsDirOps;

    VFSDEntry *rootDentry = createMountDEntry(rootInode);
    CHECK_OR_RETURN_VAL(rootDentry != NULL, NULL,
                        "devfs: failed to create root dentry\n");
    vfsSB->rootDentry = rootDentry;

    s_devfsSB = devSB;
    s_vfsSB   = vfsSB;

    // Built-in devices
    devfsRegisterDevice("null", S_IFCHR | 0666, &devNullOps);
    devfsRegisterDevice("zero", S_IFCHR | 0666, &devZeroOps);

    printf("devfs: mounted (%zu built-in devices)\n", s_devfsSB->numEntries);
    return vfsSB;
}

// ============================================================
// /dev/fb0 – linear framebuffer
// ============================================================

typedef struct {
    volatile char *virt;  // kernel virtual (HHDM) address of the framebuffer
    size_t         size;
    uint32_t       width, height, pitch;
    uint16_t       bpp;
} DevFBContext;

static DevFBContext s_fbCtx;

// ioctl commands (must match user/syscall.h)
#define FBIOMAP 1

static int devFbIoctl(VFSFile *file, unsigned int cmd, unsigned long arg)
{
    (void)file;
    if (cmd != FBIOMAP || !s_fbCtx.virt) { return -1; }

    ProcessInfo *proc = schedulerGetCurrentProcess();
    if (!proc) { return -1; }

    PageSettings settings = { .read = true, .write = true, .user = true };
    uintptr_t physAddr = (uintptr_t)paddr((void *)s_fbCtx.virt);
    VIRTUAL_ADDRESS_SV48 uaddr = mapPhysToUser(physAddr, s_fbCtx.size, settings, proc->pageTable);
    if (uaddr == 0) { return -1; }

    // Write result back into the user FBMapInfo struct (SUM is enabled by the syscall handler)
    typedef struct { void *addr; unsigned int pitch; } FBMapInfo;
    FBMapInfo *info = (FBMapInfo *)arg;
    info->addr  = (void *)uaddr;
    info->pitch = s_fbCtx.pitch;
    return 0;
}

static ssize_t devFbRead(VFSFile *file, char *buf, size_t count, loff_t *pos)
{
    (void)file;
    if (!s_fbCtx.virt) { return -1; }
    if ((size_t)*pos >= s_fbCtx.size) { return 0; }
    size_t avail = s_fbCtx.size - (size_t)*pos;
    if (count > avail) { count = avail; }
    FCL_memcpy(buf, (const char *)s_fbCtx.virt + *pos, count);
    *pos += (loff_t)count;
    return (ssize_t)count;
}

static ssize_t devFbWrite(VFSFile *file, const char *buf, size_t count, loff_t *pos)
{
    (void)file;
    if (!s_fbCtx.virt) { return -1; }
    if ((size_t)*pos >= s_fbCtx.size) { return 0; }
    size_t avail = s_fbCtx.size - (size_t)*pos;
    if (count > avail) { count = avail; }
    FCL_memcpy((char *)s_fbCtx.virt + *pos, buf, count);
    *pos += (loff_t)count;
    return (ssize_t)count;
}

static const VFSFileOpTable devFbOps = {
    .read  = devFbRead,
    .write = devFbWrite,
    .ioctl = devFbIoctl,
};

TCStatus devfsRegisterFramebuffer(uintptr_t physAddr, size_t size,
                                  uint32_t width, uint32_t height,
                                  uint32_t pitch, uint16_t bpp)
{
    s_fbCtx.virt   = (volatile char *)vaddr((void *)physAddr);
    s_fbCtx.size   = size;
    s_fbCtx.width  = width;
    s_fbCtx.height = height;
    s_fbCtx.pitch  = pitch;
    s_fbCtx.bpp    = bpp;
    return devfsRegisterDevice("fb0", S_IFCHR | 0600, &devFbOps);
}

static ssize_t devKbdRead(VFSFile *file, char *buf, size_t count, loff_t *pos)
{
    (void)file;
    size_t maxEvents = count / sizeof(VirtIOInputEvent);
    if (maxEvents == 0) { return 0; }
    size_t got   = virtIOKeyboardRead((VirtIOInputEvent *)buf, maxEvents);
    ssize_t bytes = (ssize_t)(got * sizeof(VirtIOInputEvent));
    *pos += bytes;
    return bytes;
}

static const VFSFileOpTable devKbdOps = {
    .read = devKbdRead,
};

TCStatus devfsRegisterKeyboard(void)
{
    return devfsRegisterDevice("kbd", S_IFCHR | 0400, &devKbdOps);
}
