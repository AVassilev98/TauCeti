#pragma once

#define SYS_EXIT  0
#define SYS_WRITE 1

static inline long syscall1(long num, long a0)
{
    register long a7 asm("a7") = num;
    register long arg0 asm("a0") = a0;
    asm volatile("ecall"
        : "+r"(arg0)
        : "r"(a7)
        : "memory");
    return arg0;
}

static inline long syscall3(long num, long a0, long a1, long a2)
{
    register long a7 asm("a7") = num;
    register long arg0 asm("a0") = a0;
    register long arg1 asm("a1") = a1;
    register long arg2 asm("a2") = a2;
    asm volatile("ecall"
        : "+r"(arg0)
        : "r"(a7), "r"(arg1), "r"(arg2)
        : "memory");
    return arg0;
}

static inline void exit(int code)
{
    syscall1(SYS_EXIT, code);
}

static inline long write(int fd, const char *buf, unsigned long len)
{
    return syscall3(SYS_WRITE, fd, (long)buf, (long)len);
}
