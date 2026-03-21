#pragma once

#define SYS_EXIT            0
#define SYS_WRITE           1
#define SYS_SLEEP           3
#define SYS_TICKS           4
#define SYS_OPEN            5
#define SYS_CLOSE           6
#define SYS_READ_FILE       7
#define SYS_LSEEK           8
#define SYS_IOCTL           9
#define FBIOMAP             1   // map framebuffer into user address space

typedef struct FBMapInfo
{
    void        *addr;   // user virtual address of the framebuffer
    unsigned int pitch;  // bytes per row
} FBMapInfo;

static inline long syscall0(long num)
{
    register long a7 asm("a7") = num;
    register long a0 asm("a0");
    asm volatile("ecall"
        : "=r"(a0)
        : "r"(a7)
        : "memory");
    return a0;
}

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

static inline long syscall2(long num, long a0, long a1)
{
    register long a7 asm("a7") = num;
    register long arg0 asm("a0") = a0;
    register long arg1 asm("a1") = a1;
    asm volatile("ecall"
        : "+r"(arg0)
        : "r"(a7), "r"(arg1)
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

static inline void tc_exit(int code)
{
    syscall1(SYS_EXIT, code);
}

static inline long tc_write(int fd, const char *buf, unsigned long len)
{
    return syscall3(SYS_WRITE, fd, (long)buf, (long)len);
}

static inline long sleep_ms(unsigned long ms)
{
    return syscall1(SYS_SLEEP, (long)ms);
}

static inline long get_ticks(void)
{
    return syscall0(SYS_TICKS);
}

static inline long tc_open(const char *path, int flags)
{
    return syscall2(SYS_OPEN, (long)path, (long)flags);
}

static inline long tc_close(int fd)
{
    return syscall1(SYS_CLOSE, (long)fd);
}

static inline long tc_read_file(int fd, void *buf, unsigned long len)
{
    return syscall3(SYS_READ_FILE, (long)fd, (long)buf, (long)len);
}

static inline long tc_lseek(int fd, long offset, int whence)
{
    return syscall3(SYS_LSEEK, (long)fd, (long)offset, (long)whence);
}

static inline long tc_ioctl(int fd, unsigned int cmd, long arg)
{
    return syscall3(SYS_IOCTL, (long)fd, (long)cmd, arg);
}