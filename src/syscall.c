#include "syscall.h"
#include "printf.h"
#include "riscv.h"
#include "regutils.h"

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

int64_t handle_syscall(TrapFrame *trapFrame)
{
    int64_t syscall_num = (int64_t)trapFrame->a7;

    switch (syscall_num)
    {
        case SYS_EXIT:
            return sys_exit(trapFrame);
        case SYS_WRITE:
            return sys_write(trapFrame);
        default:
            printf("Unknown syscall: %lld\n", syscall_num);
            return -1;
    }
}
