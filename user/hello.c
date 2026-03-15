#include "syscall.h"

void _start()
{
    while(1)
    {
        const char msg[] = "Hello from userspace!\n";
        write(1, msg, sizeof(msg));
    }
    while (1) {}
}
