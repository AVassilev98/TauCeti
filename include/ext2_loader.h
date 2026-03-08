#pragma once

#include "vfs.h"
#include "ext2.h"
#include "utils.h"

// Ext2 file loader for loading entire files into memory
// Useful for loading kernel modules, config files, etc.

typedef struct FileBuffer {
    void *data;           // File contents
    size_t size;          // Size in bytes
    uint32_t inodeNum;    // Source inode number
    char *path;           // Optional path (NULL if loaded by inode)
} FileBuffer;

// Load a file by inode number
// Allocates memory for the file contents using vmalloc
// Caller is responsible for freeing with freeFileBuffer
TCStatus loadFileByInode(VFSSuperBlock *sb, uint32_t inodeNum, FileBuffer **outBuffer);

// Load a file by path (e.g., "/hello.txt")
// Requires ext2Lookup to be implemented
// Allocates memory for the file contents using vmalloc
// Caller is responsible for freeing with freeFileBuffer
TCStatus loadFileByPath(VFSSuperBlock *sb, const char *path, FileBuffer **outBuffer);

// Free a file buffer allocated by loadFileByInode or loadFileByPath
void freeFileBuffer(FileBuffer *buffer);

// Convenience function: Load and copy to user-provided buffer
// Returns actual bytes read, or negative error code
ssize_t readFileToBuffer(VFSSuperBlock *sb, uint32_t inodeNum, void *buffer, size_t bufSize);

// Print file contents (for debugging)
void printFileBuffer(FileBuffer *buffer, size_t maxBytes);
