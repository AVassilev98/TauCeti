#pragma once
#include "stdint.h"
#include "process.h"

#define SYS_EXIT            0
#define SYS_WRITE           1
#define SYS_FRAMEBUFFER_INFO 2
#define SYS_SLEEP           3
#define SYS_TICKS           4

typedef struct FramebufferInfo
{
    uint32_t address;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bpp;
} FramebufferInfo;

void syscallSetFramebufferInfo(volatile void *addr, uint32_t width, uint32_t height, uint32_t pitch, uint16_t bpp);
int64_t handle_syscall(TrapFrame *trapFrame);
