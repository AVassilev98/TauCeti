#include "syscall.h"
#include "printf.h"
#include "riscv.h"
#include "regutils.h"
#include "cpuinfo.h"
#include "scheduler.h"

static FramebufferInfo s_fbInfo;

void syscallSetFramebufferInfo(volatile void *addr, uint32_t width, uint32_t height, uint32_t pitch, uint16_t bpp)
{
    s_fbInfo.address = (uint32_t)(uintptr_t)addr;
    s_fbInfo.width = width;
    s_fbInfo.height = height;
    s_fbInfo.pitch = pitch;
    s_fbInfo.bpp = bpp;
}

static int64_t sys_exit(TrapFrame *tf)
{
    printf("Process called exit with code %lld\n", tf->a0);
    // TODO: actually terminate the process
    return 0;
}

static int64_t sys_write(TrapFrame *tf)
{
    // a0 = fd, a1 = buf pointer, a2 = length
    // For now, only support fd=1 (stdout)
    if (tf->a0 == 1)
    {
        const char *buf = (const char *)tf->a1;
        size_t len = (size_t)tf->a2;

        uint64_t sstatus_val = 0;
        GET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
        FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _READABLE);
        SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

        printf("%s", buf);

        // Disable SUM again
        FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _NOT_READABLE);
        SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

        return (int64_t)len;
    }
    return -1;
}

static int64_t sys_framebuffer_info(TrapFrame *tf)
{
    // a0 = pointer to user-side FramebufferInfo struct
    FramebufferInfo *userFbInfo = (FramebufferInfo *)tf->a0;

    uint64_t sstatus_val = 0;
    GET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

    *userFbInfo = s_fbInfo;

    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _NOT_READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

    return 0;
}

static int64_t sys_sleep(TrapFrame *tf)
{
    // a0 = milliseconds to sleep
    uint64_t ms = tf->a0;
    CPUInfo *cpuInfo = getCpuInfo();
    uint64_t now = 0;
    GET_CSR_REG(TIME, now);

    uint64_t ticksToSleep = (cpuInfo->timebase * ms) / 1000;

    uint64_t wakeTime = now + ticksToSleep;

    ProcessInfo *current = schedulerGetCurrentProcess();
    current->wakeTime = wakeTime;
    current->runState = PROCESS_STATE_SLEEPING;

    // Set timer to fire at wake time if it's sooner than current stimecmp
    uint64_t stimecmp = 0;
    GET_CSR_REG(SUPERVISOR_TIME_COMPARE, stimecmp);
    if (wakeTime < stimecmp)
    {
        SET_CSR_REG(SUPERVISOR_TIME_COMPARE, wakeTime);
    }

    return 0;
}

static int64_t sys_ticks(void)
{
    uint64_t time = 0;
    GET_CSR_REG(TIME, time);
    return (int64_t)time;
}

int64_t handle_syscall(TrapFrame *trapFrame)
{
    int64_t syscall_num = (int64_t)trapFrame->a7;

    switch (syscall_num)
    {
        case SYS_EXIT:
            return sys_exit(trapFrame);
        case SYS_WRITE:
            return sys_write(trapFrame);
        case SYS_FRAMEBUFFER_INFO:
            return sys_framebuffer_info(trapFrame);
        case SYS_SLEEP:
            return sys_sleep(trapFrame);
        case SYS_TICKS:
            return sys_ticks();
        default:
            printf("Unknown syscall: %lld\n", syscall_num);
            return -1;
    }
}
