#pragma once
#include "stdint.h"
#include "process.h"

#define SYS_EXIT  0
#define SYS_WRITE 1

int64_t handle_syscall(TrapFrame *trapFrame);
