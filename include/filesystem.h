#pragma once
#include "FCL_string.h"
#include "vfs.h"
#include "utils.h"

struct FileSystemType {
        FCL_String *name;
        struct VFSDentry *(*mount) (struct FileSystemType *, int,
                FCL_String *devName, void *data);
        void (*kill_sb) (struct SuperBlock *);
};

TCStatus registerFS(struct FileSystemType *);
TCStatus unregisterFS(struct FileSystemType *);