#pragma once
#include "stdint.h"
#include "process.h"

#define SYS_EXIT            0
#define SYS_WRITE           1
#define SYS_FRAMEBUFFER_INFO 2
#define SYS_SLEEP           3
#define SYS_TICKS           4
#define SYS_OPEN            5
#define SYS_CLOSE           6
#define SYS_READ_FILE       7
#define SYS_LSEEK           8

typedef struct KFramebufferInfo
{
    uint64_t addr;
    size_t size;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bpp;
} KFramebufferInfo;

void syscallSetFramebufferInfo(uint64_t physAddr, size_t size, uint32_t width, uint32_t height, uint32_t pitch, uint16_t bpp);
int64_t handle_syscall(TrapFrame *trapFrame);
