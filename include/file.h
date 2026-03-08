#pragma once
#include "vfs.h"

typedef struct File
{
    VFSDEntry *dentry;
    size_t offset;
} File;