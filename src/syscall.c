#include "syscall.h"
#include "mmu.h"
#include "printf.h"
#include "riscv.h"
#include "regutils.h"
#include "cpuinfo.h"
#include "scheduler.h"
#include "../user/syscall.h"
#include "vfs.h"

static int64_t sys_exit(TrapFrame *tf)
{
    printf("Process called exit with code %lld\n", tf->a0);
    schedulerTerminateCurrentProcess();
    return 0;
}

static int64_t sys_write(TrapFrame *tf)
{
    // a0 = fd, a1 = buf pointer, a2 = length
    int fd = (int)tf->a0;
    const char *buf = (const char *)tf->a1;
    size_t len = (size_t)tf->a2;

    if (fd == 1 || fd == 2)
    {
        uint64_t sstatus_val = 0;
        GET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
        FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _READABLE);
        SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

        printf(buf);

        FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _NOT_READABLE);
        SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);

        return (int64_t)len;
    }

    // General file write via VFS
    uint64_t sstatus_val = 0;
    GET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    ssize_t n = vfsWrite(fd, buf, len);
    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _NOT_READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    return (int64_t)n;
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

static void sum_enable(uint64_t *sstatus_out)
{
    uint64_t sstatus_val = 0;
    GET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
    *sstatus_out = sstatus_val;
}

static void sum_disable(uint64_t sstatus_val)
{
    FIELD_SET_C(sstatus_val, SUPERVISOR_STATUS, _SUPERVISOR_USER_MEMORY, _NOT_READABLE);
    SET_CSR_REG(SUPERVISOR_STATUS, sstatus_val);
}

static int64_t sys_open(TrapFrame *tf)
{
    const char *path = (const char *)tf->a0;
    int flags = (int)tf->a1;

    uint64_t sstatus_val;
    sum_enable(&sstatus_val);
    int fd = vfsOpen(path, flags, 0);
    sum_disable(sstatus_val);

    return (int64_t)fd;
}

static int64_t sys_close(TrapFrame *tf)
{
    int fd = (int)tf->a0;
    return (int64_t)vfsClose(fd);
}

static int64_t sys_read_file(TrapFrame *tf)
{
    int fd = (int)tf->a0;
    void *buf = (void *)tf->a1;
    size_t count = (size_t)tf->a2;

    uint64_t sstatus_val;
    sum_enable(&sstatus_val);
    ssize_t n = vfsRead(fd, buf, count);
    sum_disable(sstatus_val);

    return (int64_t)n;
}

static int64_t sys_lseek(TrapFrame *tf)
{
    int fd = (int)tf->a0;
    loff_t offset = (loff_t)tf->a1;
    int whence = (int)tf->a2;
    return (int64_t)vfsLseek(fd, offset, whence);
}

static int64_t sys_ioctl(TrapFrame *tf)
{
    int fd = (int)tf->a0;
    unsigned int cmd = (unsigned int)tf->a1;
    unsigned long arg = (unsigned long)tf->a2;

    uint64_t sstatus_val;
    sum_enable(&sstatus_val);
    int r = vfsIoctl(fd, cmd, arg);
    sum_disable(sstatus_val);
    return (int64_t)r;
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
        case SYS_SLEEP:
            return sys_sleep(trapFrame);
        case SYS_TICKS:
            return sys_ticks();
        case SYS_OPEN:
            return sys_open(trapFrame);
        case SYS_CLOSE:
            return sys_close(trapFrame);
        case SYS_READ_FILE:
            return sys_read_file(trapFrame);
        case SYS_LSEEK:
            return sys_lseek(trapFrame);
        case SYS_IOCTL:
            return sys_ioctl(trapFrame);
        default:
            printf("Unknown syscall: %lld\n", syscall_num);
            return -1;
    }
}
