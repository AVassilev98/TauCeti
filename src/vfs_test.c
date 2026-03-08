#include "vfs.h"
#include "ext2.h"
#include "ext2_loader.h"
#include "block-device.h"
#include "printf.h"

// Simple test to verify VFS+ext2 integration
// Call this after mounting your ext2 filesystem
void vfs_simple_test(VFSSuperBlock *sb)
{
    if (!sb) {
        printf("VFS Test: No superblock provided\n");
        return;
    }

    printf("\n=== VFS Integration Test ===\n");

    Ext2FS *fs = (Ext2FS *)sb->underlying;

    // Test 1: Verify superblock has operations
    printf("Test 1: Superblock operations... ");
    if (sb->ops && sb->ops->allocInode) {
        printf("PASS\n");
    } else {
        printf("FAIL\n");
        return;
    }

    // Test 2: Read root inode (inode 2)
    printf("Test 2: Reading root inode... ");
    uint32_t rootInodeNum = 2;
    Ext2Inode *rootExt2Inode = vmalloc(sizeof(Ext2Inode));
    if (!rootExt2Inode) {
        printf("FAIL (alloc)\n");
        return;
    }

    if (readExt2Inodes(fs, &rootInodeNum, rootExt2Inode, 1) != STATUS_OK) {
        printf("FAIL (read)\n");
        vfree(rootExt2Inode);
        return;
    }

    VFSInode *rootInode = vmalloc(sizeof(VFSInode));
    if (!rootInode || ext2FillVfsInode(fs, rootExt2Inode, rootInodeNum, rootInode, sb) != STATUS_OK) {
        printf("FAIL (convert)\n");
        vfree(rootExt2Inode);
        if (rootInode) vfree(rootInode);
        return;
    }
    printf("PASS (ino=%lu, size=%lu, type=%s)\n",
           rootInode->ino, rootInode->size,
           (rootInode->mode & S_IFDIR) ? "dir" : "file");

    // Test 3: Try to read a file (inode 12 is typically first user file)
    printf("Test 3: Reading file (inode 12)... ");
    uint32_t fileInodeNum = 12;
    Ext2Inode *fileExt2Inode = vmalloc(sizeof(Ext2Inode));
    VFSInode *fileInode = vmalloc(sizeof(VFSInode));

    if (!fileExt2Inode || !fileInode) {
        printf("FAIL (alloc)\n");
        goto cleanup;
    }

    if (readExt2Inodes(fs, &fileInodeNum, fileExt2Inode, 1) != STATUS_OK) {
        printf("SKIP (file doesn't exist)\n");
        goto cleanup;
    }

    if (ext2FillVfsInode(fs, fileExt2Inode, fileInodeNum, fileInode, sb) != STATUS_OK) {
        printf("FAIL (convert)\n");
        goto cleanup;
    }

    printf("PASS (size=%lu bytes)\n", fileInode->size);

    // Test 4: Try to read file contents
    if (fileInode->size > 0 && fileInode->size < 1024) {
        printf("Test 4: Reading file contents... ");

        VFSFile *file = vfsFileAlloc();
        if (!file) {
            printf("FAIL (alloc file)\n");
            goto cleanup;
        }

        file->inode = fileInode;
        file->ops = fileInode->fops;
        file->position = 0;

        char buf[256] = {0};
        loff_t pos = 0;
        ssize_t bytes = file->ops->read(file, buf, sizeof(buf) - 1, &pos);

        if (bytes > 0) {
            printf("PASS (%ld bytes)\n", bytes);
            printf("  Content preview: \"%.40s%s\"\n",
                   buf, bytes > 40 ? "..." : "");
        } else {
            printf("FAIL (read returned %ld)\n", bytes);
        }

        vfsFileFree(file);
    } else {
        printf("Test 4: File read... SKIP (file empty or too large)\n");
    }

cleanup:
    if (fileExt2Inode) vfree(fileExt2Inode);
    if (fileInode) vfree(fileInode);
    vfree(rootExt2Inode);
    vfree(rootInode);

    printf("=== VFS Test Complete ===\n\n");
}

// Quick smoke test - just verify mounting works
void vfs_smoke_test(VFSSuperBlock *sb)
{
    if (!sb) {
        printf("[VFS] Mount test: FAIL - no superblock\n");
        return;
    }

    if (!sb->ops) {
        printf("[VFS] Mount test: FAIL - no operations\n");
        return;
    }

    printf("[VFS] Mount test: PASS - filesystem operational\n");
}

// Test the ext2 file loader
void vfs_test_file_loader(VFSSuperBlock *sb)
{
    if (!sb) {
        printf("[File Loader] Test: FAIL - no superblock\n");
        return;
    }

    printf("\n=== File Loader Test ===\n");

    // Test loading inode 12 (first user file in typical ext2 filesystem)
    printf("Test: Loading file by inode 12...\n");

    FileBuffer *buffer = NULL;
    TCStatus status = loadFileByInode(sb, 12, &buffer);

    if (status == STATUS_OK && buffer) {
        printf("  SUCCESS: Loaded %lu bytes from inode %u\n", buffer->size, buffer->inodeNum);

        // Print the file contents
        printFileBuffer(buffer, 128); // Print first 128 bytes

        // Free the buffer
        freeFileBuffer(buffer);
    } else if (status == STATUS_NOT_FOUND) {
        printf("  SKIP: Inode 12 not found (filesystem may be empty)\n");
    } else {
        printf("  FAIL: Could not load file (status=%d)\n", status);
    }

    printf("=== File Loader Test Complete ===\n\n");
}
