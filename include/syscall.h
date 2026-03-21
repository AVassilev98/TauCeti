#pragma once
#include "stdint.h"
#include "process.h"

#define SYS_EXIT            0
#define SYS_WRITE           1
#define SYS_SLEEP           3
#define SYS_TICKS           4
#define SYS_OPEN            5
#define SYS_CLOSE           6
#define SYS_READ_FILE       7
#define SYS_LSEEK           8
#define SYS_IOCTL           9

int64_t handle_syscall(TrapFrame *trapFrame);
