#pragma once

#include "vfs.h"

// Simple VFS integration test
// Call after mounting ext2 to verify everything works
void vfs_simple_test(VFSSuperBlock *sb);

// Quick smoke test - just checks mount succeeded
void vfs_smoke_test(VFSSuperBlock *sb);

// Test the ext2 file loader
void vfs_test_file_loader(VFSSuperBlock *sb);
