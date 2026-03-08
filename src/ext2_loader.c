#include "ext2_loader.h"
#include "ext2.h"
#include "vfs.h"
#include "printf.h"
#include "kalloc.h"
#include "FCL_string.h"

// Load a file by inode number into memory
TCStatus loadFileByInode(VFSSuperBlock *sb, uint32_t inodeNum, FileBuffer **outBuffer)
{
    if (!sb || !outBuffer) {
        return STATUS_INVALID_ARG;
    }

    Ext2FS *fs = (Ext2FS *)sb->underlying;
    if (!fs) {
        return STATUS_INVALID_ARG;
    }

    // Read the ext2 inode
    Ext2Inode *ext2Inode = vmalloc(sizeof(Ext2Inode));
    if (!ext2Inode) {
        return STATUS_BAD_ALLOC;
    }

    TCStatus status = readExt2Inodes(fs, &inodeNum, ext2Inode, 1);
    if (status != STATUS_OK) {
        vfree(ext2Inode);
        return status;
    }

    // Convert to VFS inode
    VFSInode *vfsInode = vmalloc(sizeof(VFSInode));
    if (!vfsInode) {
        vfree(ext2Inode);
        return STATUS_BAD_ALLOC;
    }

    status = ext2FillVfsInode(fs, ext2Inode, inodeNum, vfsInode, sb);
    if (status != STATUS_OK) {
        vfree(ext2Inode);
        vfree(vfsInode);
        return status;
    }

    // Check if it's a regular file
    if ((vfsInode->mode & S_IFMT) != S_IFREG) {
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_INVALID_ARG; // Not a regular file
    }

    size_t fileSize = vfsInode->size;
    if (fileSize == 0) {
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_INVALID_ARG; // Empty file
    }

    // Allocate buffer for file contents
    void *fileData = vmalloc(fileSize);
    if (!fileData) {
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_BAD_ALLOC;
    }

    // Create a VFSFile to use for reading
    VFSFile *file = vfsFileAlloc();
    if (!file) {
        vfree(fileData);
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_BAD_ALLOC;
    }

    file->inode = vfsInode;
    file->ops = vfsInode->fops;
    file->position = 0;

    // Read the entire file
    loff_t pos = 0;
    ssize_t bytesRead = file->ops->read(file, (char *)fileData, fileSize, &pos);

    if (bytesRead < 0 || (size_t)bytesRead != fileSize) {
        vfsFileFree(file);
        vfree(fileData);
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_INVALID_STATE;
    }

    // Allocate FileBuffer structure
    FileBuffer *buffer = vmalloc(sizeof(FileBuffer));
    if (!buffer) {
        vfsFileFree(file);
        vfree(fileData);
        vfree(ext2Inode);
        vfree(vfsInode);
        return STATUS_BAD_ALLOC;
    }

    buffer->data = fileData;
    buffer->size = fileSize;
    buffer->inodeNum = inodeNum;
    buffer->path = NULL;

    // Clean up temporary structures
    vfsFileFree(file);
    vfree(ext2Inode);
    // Note: vfsInode is freed by vfsFileFree

    *outBuffer = buffer;
    return STATUS_OK;
}

// Load a file by path (stub - requires ext2Lookup implementation)
TCStatus loadFileByPath(VFSSuperBlock *sb, const char *path, FileBuffer **outBuffer)
{
    if (!sb || !path || !outBuffer) {
        return STATUS_INVALID_ARG;
    }

    // TODO: Implement path resolution using ext2Lookup
    // For now, return not implemented
    printf("loadFileByPath: Not yet implemented (requires ext2Lookup)\n");
    return STATUS_UNSUPPORTED;
}

// Free a file buffer
void freeFileBuffer(FileBuffer *buffer)
{
    if (!buffer) {
        return;
    }

    if (buffer->data) {
        vfree(buffer->data);
    }

    if (buffer->path) {
        vfree(buffer->path);
    }

    vfree(buffer);
}

// Convenience function: read file directly to user buffer
ssize_t readFileToBuffer(VFSSuperBlock *sb, uint32_t inodeNum, void *buffer, size_t bufSize)
{
    if (!sb || !buffer || bufSize == 0) {
        return -1;
    }

    FileBuffer *fileBuffer = NULL;
    TCStatus status = loadFileByInode(sb, inodeNum, &fileBuffer);
    if (status != STATUS_OK) {
        return -1;
    }

    size_t copySize = fileBuffer->size < bufSize ? fileBuffer->size : bufSize;
    FCL_memcpy(buffer, fileBuffer->data, copySize);

    ssize_t result = (ssize_t)copySize;
    freeFileBuffer(fileBuffer);

    return result;
}

// Print file buffer contents (for debugging)
void printFileBuffer(FileBuffer *buffer, size_t maxBytes)
{
    if (!buffer) {
        printf("FileBuffer: NULL\n");
        return;
    }

    printf("FileBuffer:\n");
    printf("  Inode: %u\n", buffer->inodeNum);
    printf("  Size: %lu bytes\n", buffer->size);
    if (buffer->path) {
        printf("  Path: %s\n", buffer->path);
    }

    if (buffer->data && buffer->size > 0) {
        printf("  Content preview (%lu bytes):\n", maxBytes < buffer->size ? maxBytes : buffer->size);

        size_t printSize = maxBytes < buffer->size ? maxBytes : buffer->size;
        char *data = (char *)buffer->data;

        // Print in hex and ASCII
        for (size_t i = 0; i < printSize; i += 16) {
            printf("    %04lx: ", i);

            // Hex
            for (size_t j = 0; j < 16 && (i + j) < printSize; j++) {
                printf("%02x ", (unsigned char)data[i + j]);
            }

            // Padding
            for (size_t j = printSize - i; j < 16 && j < printSize; j++) {
                printf("   ");
            }

            printf(" |");

            // ASCII
            for (size_t j = 0; j < 16 && (i + j) < printSize; j++) {
                char c = data[i + j];
                if (c >= 32 && c <= 126) {
                    printf("%c", c);
                } else {
                    printf(".");
                }
            }

            printf("|\n");
        }

        if (buffer->size > maxBytes) {
            printf("    ... (%lu more bytes)\n", buffer->size - maxBytes);
        }
    }
}
