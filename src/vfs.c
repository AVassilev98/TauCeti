#include "vfs.h"
#include "FCL_string.h"
#include "ext2.h"
#include "kalloc.h"

VFSContext s_context;

#define dentry_cache_init   FCL_VFSDEntryMetadata_VFSDEntry_LRU_init
#define dentry_cache_get    FCL_VFSDEntryMetadata_VFSDEntry_LRU_get
#define dentry_cache_put    FCL_VFSDEntryMetadata_VFSDEntry_LRU_put

#define DENTRY_CACHE_CAPACITY 4096

TCStatus registerFS(VFSContext *context, VFSFileSystemType *fileSystemType)
{
    FCL_VFSFileSystemType_DListNode *fsNode = FCL_VFSFileSystemType_dlist_node_make(&context->registeredFileSystems);
    CHECK_OR_RETURN_VAL(fsNode != NULL, STATUS_BAD_ALLOC, "Failed to allocate filesystem node!\n");
    FCL_memcpy(&fsNode->data, fileSystemType, sizeof(VFSFileSystemType));

    return STATUS_OK;
}

VFSContext *getVFSContext() { return &s_context; }
TCStatus initializeVFSContext(FCL_Allocator *allocator)
{
    CHECK_OR_RETURN_VAL(FCL_VFSMountpoint_dlist_init(allocator, &s_context.mountPointList) == FCL_OK, STATUS_INVALID_STATE, "");
    CHECK_OR_RETURN_VAL(FCL_VFSFileSystemType_dlist_init(allocator, &s_context.registeredFileSystems) == FCL_OK, STATUS_INVALID_STATE, "");
    CHECK_OR_RETURN_VAL(dentry_cache_init(allocator, &s_context.dEntryCache, DENTRY_CACHE_CAPACITY) == FCL_OK, STATUS_INVALID_STATE, "");
    s_context.allocator = allocator;

    // Register all filesystem types
    CHECK_OK_OR_RETURN(registerFS(&s_context, &ext2FileSystemType), "Failed to register EXT2 FS");

    return STATUS_OK;
}

VFSDEntry *createMountDEntry(VFSInode *inode)
{
    VFSDEntry *entry = NULL;
    FCL_String *rootNodeName = NULL;

    entry = vmalloc(sizeof(VFSDEntry));
    CHECK_OR_GOTO(entry != NULL, error, "Failed to vmalloc DEntry");

    rootNodeName = FCL_String_allocate(getGenericKernelAllocator(), VFS_INODE_NAME_MAXSIZE);
    CHECK_OR_GOTO(rootNodeName != NULL, error, "Failed to vmalloc rootNode name");

    *entry = (VFSDEntry){
        .inode = inode,
        .name = rootNodeName,
        .parent = NULL,
        .refcnt = 0,
    };

    return entry;

error:
    if (entry != NULL) { vfree(entry); }
    if (rootNodeName != NULL) { FCL_String_destroy(rootNodeName); }

    return NULL;
}

// ====================
// DEntry Operations
// ====================

void vfsDEntryGet(VFSDEntry *dentry)
{
    if (dentry) {
        dentry->refcnt++;
    }
}

void vfsDEntryPut(VFSDEntry *dentry)
{
    if (dentry && dentry->refcnt > 0) {
        dentry->refcnt--;
        if (dentry->refcnt == 0) {
            // DEntry will be evicted by LRU cache when needed
        }
    }
}

VFSDEntry *vfsDEntryLookup(VFSDEntry *parent, const char *name)
{
    if (!parent || !parent->inode || !parent->inode->ops || !parent->inode->ops->lookup) {
        return NULL;
    }

    // Allocate a dentry with the lookup name
    FCL_String *nameStr = FCL_String_copy_cstr(getGenericKernelAllocator(), name, VFS_INODE_NAME_MAXSIZE);
    if (!nameStr) { return NULL; }

    VFSDEntry *entry = vmalloc(sizeof(VFSDEntry));
    if (!entry) {
        FCL_String_destroy(nameStr);
        return NULL;
    }

    *entry = (VFSDEntry){
        .parent = parent,
        .name = nameStr,
        .inode = NULL,
        .refcnt = 0,
    };

    VFSDEntry *result = parent->inode->ops->lookup(parent->inode, entry, 0);
    if (!result) {
        FCL_String_destroy(nameStr);
        vfree(entry);
        return NULL;
    }

    parent->refcnt++;
    return result;
}

// ====================
// Inode Operations
// ====================

VFSInode *vfsInodeAlloc(VFSSuperBlock *sb)
{
    if (!sb || !sb->ops || !sb->ops->allocInode) {
        return NULL;
    }
    return sb->ops->allocInode(sb);
}

void vfsInodeFree(VFSInode *inode)
{
    if (!inode || !inode->sb || !inode->sb->ops) {
        return;
    }

    if (inode->sb->ops->freeInode) {
        inode->sb->ops->freeInode(inode);
    }
}

TCStatus vfsInodeInit(VFSInode *inode, VFSSuperBlock *sb, umode_t mode)
{
    CHECK_OR_RETURN_VAL(inode != NULL, STATUS_INVALID_ARG, "Inode is NULL\n");
    CHECK_OR_RETURN_VAL(sb != NULL, STATUS_INVALID_ARG, "Superblock is NULL\n");

    inode->sb = sb;
    inode->mode = mode;
    inode->uid = 0;
    inode->gid = 0;
    inode->size = 0;
    inode->nlink = 1;
    inode->rdev = 0;

    // TODO: Get current time
    inode->atime = 0;
    inode->mtime = 0;
    inode->ctime = 0;

    return STATUS_OK;
}

// ====================
// File Operations
// ====================

VFSFile *vfsFileAlloc(void)
{
    VFSFile *file = vmalloc(sizeof(VFSFile));
    if (!file) {
        return NULL;
    }

    file->dentry = NULL;
    file->inode = NULL;
    file->ops = NULL;
    file->position = 0;
    file->flags = 0;
    file->mode = 0;
    file->private_data = NULL;
    file->refcount = 1;

    return file;
}

void vfsFileFree(VFSFile *file)
{
    if (file) {
        vfree(file);
    }
}

TCStatus vfsFileOpen(VFSFile *file, VFSDEntry *dentry, unsigned int flags)
{
    CHECK_OR_RETURN_VAL(file != NULL, STATUS_INVALID_ARG, "File is NULL\n");
    CHECK_OR_RETURN_VAL(dentry != NULL, STATUS_INVALID_ARG, "DEntry is NULL\n");
    CHECK_OR_RETURN_VAL(dentry->inode != NULL, STATUS_INVALID_ARG, "Inode is NULL\n");

    file->dentry = dentry;
    file->inode = dentry->inode;
    file->flags = flags;
    file->position = 0;

    // Set file operations from inode
    file->ops = dentry->inode->fops;

    // Set file mode based on flags
    if (flags & O_RDWR) {
        file->mode = FMODE_READ | FMODE_WRITE;
    } else if (flags & O_WRONLY) {
        file->mode = FMODE_WRITE;
    } else {
        file->mode = FMODE_READ;
    }

    // Call filesystem-specific open if available
    if (file->ops && file->ops->open) {
        int ret = file->ops->open(file->inode, file);
        if (ret != 0) {
            return STATUS_INVALID_STATE;
        }
    }

    vfsDEntryGet(dentry);
    return STATUS_OK;
}

TCStatus vfsFileClose(VFSFile *file)
{
    CHECK_OR_RETURN_VAL(file != NULL, STATUS_INVALID_ARG, "File is NULL\n");

    if (file->refcount > 0) {
        file->refcount--;
    }

    if (file->refcount == 0) {
        // Call filesystem-specific release if available
        if (file->ops && file->ops->release && file->inode) {
            file->ops->release(file->inode, file);
        }

        if (file->dentry) {
            vfsDEntryPut(file->dentry);
        }

        vfsFileFree(file);
    }

    return STATUS_OK;
}

// ====================
// File Descriptor Operations
// ====================

TCStatus vfsFdTableInit(VFSFileDescriptorTable *table)
{
    CHECK_OR_RETURN_VAL(table != NULL, STATUS_INVALID_ARG, "FD table is NULL\n");

    table->fds = vmalloc(sizeof(VFSFileDescriptor *) * VFS_MAX_OPEN_FILES);
    CHECK_OR_RETURN_VAL(table->fds != NULL, STATUS_BAD_ALLOC, "Failed to allocate FD table\n");

    for (size_t i = 0; i < VFS_MAX_OPEN_FILES; i++) {
        table->fds[i] = NULL;
    }

    table->max_fds = VFS_MAX_OPEN_FILES;
    table->next_fd = 0;

    return STATUS_OK;
}

void vfsFdTableDestroy(VFSFileDescriptorTable *table)
{
    if (!table || !table->fds) {
        return;
    }

    for (size_t i = 0; i < table->max_fds; i++) {
        if (table->fds[i]) {
            if (table->fds[i]->file) {
                vfsFileClose(table->fds[i]->file);
            }
            vfree(table->fds[i]);
        }
    }

    vfree(table->fds);
    table->fds = NULL;
}

int vfsFdAlloc(VFSFileDescriptorTable *table, VFSFile *file, int flags)
{
    if (!table || !file) {
        return -1;
    }

    // Find first free fd
    int fd = -1;
    for (size_t i = 0; i < table->max_fds; i++) {
        if (table->fds[i] == NULL) {
            fd = i;
            break;
        }
    }

    if (fd < 0) {
        return -1; // No free file descriptors
    }

    VFSFileDescriptor *fdesc = vmalloc(sizeof(VFSFileDescriptor));
    if (!fdesc) {
        return -1;
    }

    fdesc->file = file;
    fdesc->flags = flags;
    table->fds[fd] = fdesc;

    return fd;
}

VFSFile *vfsFdGetFile(VFSFileDescriptorTable *table, int fd)
{
    if (!table || fd < 0 || (size_t)fd >= table->max_fds) {
        return NULL;
    }

    VFSFileDescriptor *fdesc = table->fds[fd];
    if (!fdesc) {
        return NULL;
    }

    return fdesc->file;
}

TCStatus vfsFdClose(VFSFileDescriptorTable *table, int fd)
{
    if (!table || fd < 0 || (size_t)fd >= table->max_fds) {
        return STATUS_INVALID_ARG;
    }

    VFSFileDescriptor *fdesc = table->fds[fd];
    if (!fdesc) {
        return STATUS_INVALID_ARG;
    }

    if (fdesc->file) {
        vfsFileClose(fdesc->file);
    }

    vfree(fdesc);
    table->fds[fd] = NULL;

    return STATUS_OK;
}

// ====================
// Path Resolution
// ====================

TCStatus vfsPathWalk(const char *pathname, VFSDEntry *root, VFSDEntry **result)
{
    CHECK_OR_RETURN_VAL(pathname != NULL, STATUS_INVALID_ARG, "Pathname is NULL\n");
    CHECK_OR_RETURN_VAL(root != NULL, STATUS_INVALID_ARG, "Root dentry is NULL\n");
    CHECK_OR_RETURN_VAL(result != NULL, STATUS_INVALID_ARG, "Result pointer is NULL\n");

    VFSDEntry *current = root;
    const char *p = pathname;

    // Skip leading slash
    while (*p == '/') { p++; }

    // Empty path or just "/" means root
    if (*p == '\0') {
        *result = root;
        vfsDEntryGet(root);
        return STATUS_OK;
    }

    while (*p != '\0') {
        // Extract the next path component
        const char *compStart = p;
        while (*p != '/' && *p != '\0') { p++; }
        size_t compLen = p - compStart;

        // Skip trailing slashes
        while (*p == '/') { p++; }

        // Skip "." (current directory)
        if (compLen == 1 && compStart[0] == '.') {
            continue;
        }

        // Handle ".." (parent directory)
        if (compLen == 2 && compStart[0] == '.' && compStart[1] == '.') {
            if (current->parent) {
                current = current->parent;
            }
            continue;
        }

        // Build a null-terminated component name
        char component[VFS_INODE_NAME_MAXSIZE];
        if (compLen >= VFS_INODE_NAME_MAXSIZE) {
            return STATUS_INVALID_ARG;
        }
        FCL_memcpy(component, compStart, compLen);
        component[compLen] = '\0';

        // Look up this component in the current directory
        VFSDEntry *child = vfsDEntryLookup(current, component);
        if (!child) {
            return STATUS_NOT_FOUND;
        }

        current = child;
    }

    *result = current;
    vfsDEntryGet(current);
    return STATUS_OK;
}

static bool pathHasPrefix(const char *path, const char *prefix)
{
    size_t plen = FCL_strlen(prefix);
    if (plen == 1 && prefix[0] == '/') { return true; }
    for (size_t i = 0; i < plen; i++) {
        if (path[i] != prefix[i]) { return false; }
    }
    return path[plen] == '/' || path[plen] == '\0';
}

TCStatus vfsPathLookup(const char *pathname, unsigned int flags, VFSPath *result)
{
    CHECK_OR_RETURN_VAL(pathname != NULL, STATUS_INVALID_ARG, "Pathname is NULL\n");
    CHECK_OR_RETURN_VAL(result != NULL, STATUS_INVALID_ARG, "Result pointer is NULL\n");

    VFSContext *ctx = getVFSContext();
    CHECK_OR_RETURN_VAL(ctx != NULL, STATUS_INVALID_STATE, "VFS context not initialized\n");
    CHECK_OR_RETURN_VAL(ctx->mountPointList.head != NULL, STATUS_NOT_FOUND,
                        "No filesystems mounted\n");

    VFSMountpoint *bestMnt = NULL;
    size_t         bestLen = 0;

    for (FCL_VFSMountpoint_DListNode *node = ctx->mountPointList.head;
         node != NULL; node = node->next) {
        VFSMountpoint *mnt = &node->data;
        if (!mnt->rootDentry) { continue; }
        const char *target = (mnt->target[0] != '\0') ? mnt->target : "/";
        size_t tlen = FCL_strlen(target);
        if (tlen > bestLen && pathHasPrefix(pathname, target)) {
            bestMnt = mnt;
            bestLen = tlen;
        }
    }

    CHECK_OR_RETURN_VAL(bestMnt != NULL, STATUS_NOT_FOUND,
                        "No mountpoint found for path '%s'\n", pathname);

    const char *remaining = (bestLen > 1) ? (pathname + bestLen) : pathname;

    VFSDEntry *found = NULL;
    TCStatus status = vfsPathWalk(remaining, bestMnt->rootDentry, &found);
    if (status != STATUS_OK) {
        return status;
    }

    result->dentry = found;
    result->mnt    = bestMnt;
    return STATUS_OK;
}

TCStatus vfsSync(void)
{
    VFSContext *ctx = getVFSContext();
    if (!ctx) {
        return STATUS_INVALID_STATE;
    }

    return STATUS_OK;
}

TCStatus vfsSyncFS(VFSSuperBlock *sb)
{
    CHECK_OR_RETURN_VAL(sb != NULL, STATUS_INVALID_ARG, "Superblock is NULL\n");

    return STATUS_OK;
}

static VFSFileDescriptorTable g_fdTable = {0};

static TCStatus ensureFdTableInitialized(void)
{
    static bool initialized = false;
    if (!initialized) {
        TCStatus status = vfsFdTableInit(&g_fdTable);
        if (status == STATUS_OK) {
            initialized = true;
        }
        return status;
    }
    return STATUS_OK;
}

int vfsOpen(const char *pathname, int flags, mode_t mode)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    // Resolve the path to an inode
    VFSPath path = {};
    if (vfsPathLookup(pathname, 0, &path) != STATUS_OK) {
        return -1;
    }

    // Allocate a file structure
    VFSFile *file = vfsFileAlloc();
    if (!file) {
        vfsDEntryPut(path.dentry);
        return -1;
    }

    // Open the file
    if (vfsFileOpen(file, path.dentry, flags) != STATUS_OK) {
        vfsFileFree(file);
        vfsDEntryPut(path.dentry);
        return -1;
    }

    // Allocate a file descriptor
    int fd = vfsFdAlloc(&g_fdTable, file, 0);
    if (fd < 0) {
        vfsFileClose(file);
        return -1;
    }

    return fd;
}

ssize_t vfsRead(int fd, void *buf, size_t count)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file) {
        printf("vfsRead: invalid fd %d\n", fd);
        return -1;
    }

    if (!file->ops || !file->ops->read) {
        printf("vfsRead: no read operation for fd %d\n", fd);
        return -1;
    }

    return file->ops->read(file, (char *)buf, count, &file->position);
}

ssize_t vfsWrite(int fd, const void *buf, size_t count)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file) {
        printf("vfsWrite: invalid fd %d\n", fd);
        return -1;
    }

    if (!file->ops || !file->ops->write) {
        printf("vfsWrite: no write operation for fd %d\n", fd);
        return -1;
    }

    return file->ops->write(file, (const char *)buf, count, &file->position);
}

int vfsClose(int fd)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    TCStatus status = vfsFdClose(&g_fdTable, fd);
    return (status == STATUS_OK) ? 0 : -1;
}

loff_t vfsLseek(int fd, loff_t offset, int whence)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file) {
        return -1;
    }

    // If filesystem provides llseek, use it
    if (file->ops && file->ops->llseek) {
        return file->ops->llseek(file, offset, whence);
    }

    // Default implementation
    loff_t new_pos;
    switch (whence) {
        case SEEK_SET:
            new_pos = offset;
            break;
        case SEEK_CUR:
            new_pos = file->position + offset;
            break;
        case SEEK_END:
            new_pos = file->inode->size + offset;
            break;
        default:
            return -1;
    }

    if (new_pos < 0) {
        return -1;
    }

    file->position = new_pos;
    return new_pos;
}

int vfsIoctl(int fd, unsigned int cmd, unsigned long arg)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file) {
        return -1;
    }

    if (!file->ops || !file->ops->ioctl) {
        return -1;
    }

    return file->ops->ioctl(file, cmd, arg);
}

int vfsMkdir(const char *pathname, mode_t mode)
{
    // TODO: Implement directory creation
    printf("vfsMkdir: %s (mode=%x)\n", pathname, mode);
    return -1;
}

int vfsRmdir(const char *pathname)
{
    // TODO: Implement directory removal
    printf("vfsRmdir: %s\n", pathname);
    return -1;
}

int vfsReaddir(int fd, void *dirent, filldir_t filldir)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file) {
        return -1;
    }

    if (!file->ops || !file->ops->readdir) {
        return -1;
    }

    return file->ops->readdir(file, dirent, filldir);
}

int vfsStat(const char *pathname, struct stat *statbuf)
{
    if (!statbuf) { return -1; }

    VFSPath path = {};
    if (vfsPathLookup(pathname, 0, &path) != STATUS_OK) {
        return -1;
    }

    VFSInode *inode = path.dentry->inode;
    statbuf->st_dev = 0;
    statbuf->st_ino = inode->ino;
    statbuf->st_mode = inode->mode;
    statbuf->st_nlink = inode->nlink;
    statbuf->st_uid = inode->uid;
    statbuf->st_gid = inode->gid;
    statbuf->st_rdev = inode->rdev;
    statbuf->st_size = inode->size;
    statbuf->st_atime = inode->atime;
    statbuf->st_mtime = inode->mtime;
    statbuf->st_ctime = inode->ctime;
    statbuf->st_blksize = 4096;
    statbuf->st_blocks = (inode->size + 511) / 512;

    vfsDEntryPut(path.dentry);
    return 0;
}

int vfsFstat(int fd, struct stat *statbuf)
{
    if (ensureFdTableInitialized() != STATUS_OK) {
        return -1;
    }

    VFSFile *file = vfsFdGetFile(&g_fdTable, fd);
    if (!file || !file->inode || !statbuf) {
        return -1;
    }

    VFSInode *inode = file->inode;
    statbuf->st_dev = 0;  // TODO: Get from superblock
    statbuf->st_ino = inode->ino;
    statbuf->st_mode = inode->mode;
    statbuf->st_nlink = inode->nlink;
    statbuf->st_uid = inode->uid;
    statbuf->st_gid = inode->gid;
    statbuf->st_rdev = inode->rdev;
    statbuf->st_size = inode->size;
    statbuf->st_atime = inode->atime;
    statbuf->st_mtime = inode->mtime;
    statbuf->st_ctime = inode->ctime;
    statbuf->st_blksize = 4096;  // TODO: Get from filesystem
    statbuf->st_blocks = (inode->size + 511) / 512;

    return 0;
}

int vfsLink(const char *oldpath, const char *newpath)
{
    // TODO: Implement hard link creation
    printf("vfsLink: %s -> %s\n", oldpath, newpath);
    return -1;
}

int vfsUnlink(const char *pathname)
{
    // TODO: Implement file deletion
    printf("vfsUnlink: %s\n", pathname);
    return -1;
}

int vfsSymlink(const char *target, const char *linkpath)
{
    // TODO: Implement symbolic link creation
    printf("vfsSymlink: %s -> %s\n", linkpath, target);
    return -1;
}

int vfsReadlink(const char *pathname, char *buf, size_t bufsiz)
{
    // TODO: Implement symbolic link reading
    printf("vfsReadlink: %s\n", pathname);
    return -1;
}

int vfsRename(const char *oldpath, const char *newpath)
{
    // TODO: Implement file rename
    printf("vfsRename: %s -> %s\n", oldpath, newpath);
    return -1;
}

TCStatus vfsMount(const char *source, const char *target, const char *fstype,
                  unsigned long mountflags, void *data)
{
    VFSContext *ctx = getVFSContext();
    CHECK_OR_RETURN_VAL(ctx != NULL, STATUS_INVALID_STATE, "VFS context not initialized\n");
    CHECK_OR_RETURN_VAL(fstype != NULL, STATUS_INVALID_ARG, "Filesystem type is NULL\n");

    FCL_StringView fstypeView = { .data = fstype, .len = FCL_strlen(fstype) };
    VFSFileSystemType *foundFS = NULL;

    for (FCL_VFSFileSystemType_DListNode *node = ctx->registeredFileSystems.head;
         node != NULL; node = node->next) {
        if (FCL_StringView_eql(node->data.name, &fstypeView)) {
            foundFS = &node->data;
            break;
        }
    }
    CHECK_OR_RETURN_VAL(foundFS != NULL, STATUS_NOT_FOUND, "Filesystem type '%s' not registered\n", fstype);
    CHECK_OR_RETURN_VAL(foundFS->mount != NULL, STATUS_UNSUPPORTED, "Filesystem has no mount callback\n");

    BlockDevice *bd = (BlockDevice *)data;
    CHECK_OR_RETURN_VAL(bd != NULL, STATUS_INVALID_ARG, "Block device is NULL\n");

    VFSSuperBlock *sb = foundFS->mount(foundFS, bd, mountflags, NULL);
    CHECK_OR_RETURN_VAL(sb != NULL, STATUS_INVALID_STATE, "Filesystem mount failed\n");
    CHECK_OR_RETURN_VAL(sb->rootDentry != NULL, STATUS_INVALID_STATE, "Filesystem did not create root dentry\n");

    FCL_VFSMountpoint_DListNode *mntNode = FCL_VFSMountpoint_dlist_node_make(&ctx->mountPointList);
    CHECK_OR_RETURN_VAL(mntNode != NULL, STATUS_BAD_ALLOC, "Failed to allocate mountpoint node\n");

    mntNode->data = (VFSMountpoint){
        .rootDentry = sb->rootDentry,
        .sb = sb,
    };

    FCL_VFSMountpoint_dlist_append_node(&ctx->mountPointList, mntNode);

    printf("vfsMount: mounted %s on %s (type %s)\n", source, target, fstype);
    return STATUS_OK;
}

TCStatus vfsUmount(const char *target, int flags)
{
    printf("vfsUmount: %s\n", target);
    return STATUS_UNSUPPORTED;
}