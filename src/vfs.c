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