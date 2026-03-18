// Minimal stdlib for doom on TauCeti

#include "../../syscall.h"

void exit(int code)
{
    tc_exit(code);
    __builtin_unreachable();
}

int atoi(const char *s)
{
    if (!s) return 0;
    int neg = 0, val = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') val = val * 10 + (*s++ - '0');
    return neg ? -val : val;
}

double atof(const char *s)
{
    if (!s) return 0.0;
    double val = 0.0, frac = 0.0, div = 1.0;
    int neg = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') val = val * 10.0 + (*s++ - '0');
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') {
            frac = frac * 10.0 + (*s++ - '0');
            div *= 10.0;
        }
        val += frac / div;
    }
    return neg ? -val : val;
}

// Stubs for filesystem operations doom tries to call
int mkdir(const char *path, unsigned int mode)
{
    (void)path; (void)mode;
    return -1;
}

int remove(const char *path)
{
    (void)path;
    return -1;
}

int rename(const char *old, const char *new)
{
    (void)old; (void)new;
    return -1;
}

int system(const char *cmd)
{
    (void)cmd;
    return -1;
}
