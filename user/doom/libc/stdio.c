// Minimal stdio for doom on TauCeti
// printf family + stub file I/O

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "../../syscall.h"

// FILE type - minimal
typedef struct _FILE {
    int fd;
    int eof;
    int error;
} FILE;

static FILE _stdin_f  = { 0, 0, 0 };
static FILE _stdout_f = { 1, 0, 0 };
static FILE _stderr_f = { 2, 0, 0 };

FILE *stdin  = &_stdin_f;
FILE *stdout = &_stdout_f;
FILE *stderr = &_stderr_f;

// _impure_ptr - newlib reentrancy struct stub
// Doom references this through fprintf(stderr, ...)
struct _reent { int _errno; };
static struct _reent impure_data = { 0 };
struct _reent *_impure_ptr = &impure_data;

// errno
int errno = 0;
int *__errno(void) { return &errno; }

// ctype table
const unsigned char _ctype_[256 + 1] = {
    0, // EOF
    // 0x00-0x1F control chars
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20, 0x20,0x08,0x08,0x08,0x08,0x08,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20, 0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    // 0x20-0x2F: space ! " # $ % & ' ( ) * + , - . /
    0x48,0x10,0x10,0x10,0x10,0x10,0x10,0x10, 0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,
    // 0x30-0x39: digits
    0x04,0x04,0x04,0x04,0x04,0x04,0x04,0x04, 0x04,0x04,
    // 0x3A-0x40: : ; < = > ? @
    0x10,0x10,0x10,0x10,0x10,0x10,0x10,
    // 0x41-0x5A: uppercase
    0x41,0x41,0x41,0x41,0x41,0x41, 0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,
    0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01, 0x01,0x01,
    // 0x5B-0x60: [ \ ] ^ _ `
    0x10,0x10,0x10,0x10,0x10,0x10,
    // 0x61-0x7A: lowercase
    0x42,0x42,0x42,0x42,0x42,0x42, 0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,
    0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02, 0x02,0x02,
    // 0x7B-0x7F: { | } ~ DEL
    0x10,0x10,0x10,0x10,0x20,
    // 0x80-0xFF: high bytes
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
};

// ---- Output helpers ----

static void out_char_fd(char c, int fd)
{
    tc_write(fd, &c, 1);
}


// ---- vsnprintf core ----

struct print_ctx {
    char *buf;
    size_t pos;
    size_t max;
    int fd;      // -1 for buffer mode
    int count;
};

static void ctx_putc(struct print_ctx *ctx, char c)
{
    ctx->count++;
    if (ctx->buf) {
        if (ctx->pos + 1 < ctx->max)
            ctx->buf[ctx->pos] = c;
        ctx->pos++;
    } else if (ctx->fd >= 0) {
        out_char_fd(c, ctx->fd);
    }
}

static void ctx_puts(struct print_ctx *ctx, const char *s)
{
    while (*s) ctx_putc(ctx, *s++);
}

static void print_uint(struct print_ctx *ctx, unsigned long val, int base, int width, char pad, int uppercase)
{
    char tmp[20];
    int i = 0;
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";

    if (val == 0) tmp[i++] = '0';
    while (val) {
        tmp[i++] = digits[val % base];
        val /= base;
    }
    while (i < width) tmp[i++] = pad;
    while (i--) ctx_putc(ctx, tmp[i]);
}

static int do_printf(struct print_ctx *ctx, const char *fmt, va_list ap)
{
    if (!ctx || !fmt)
    {
        return -1;
    }
    while (*fmt) {
        if (*fmt != '%') {
            ctx_putc(ctx, *fmt++);
            continue;
        }
        fmt++; // skip %

        // flags
        char pad = ' ';
        int left = 0;
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { pad = '0'; fmt++; }

        // width
        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');

        // precision (consume but mostly ignore)
        int prec = -1;
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
            else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
        }

        // length
        int is_long = 0;
        if (*fmt == 'l') { is_long = 1; fmt++; if (*fmt == 'l') { is_long = 2; fmt++; } }
        else if (*fmt == 'h') { fmt++; if (*fmt == 'h') fmt++; }
        else if (*fmt == 'z') { is_long = 1; fmt++; }

        (void)left;

        switch (*fmt) {
        case 'd': case 'i': {
            long val = is_long ? va_arg(ap, long) : va_arg(ap, int);
            if (val < 0) { ctx_putc(ctx, '-'); val = -val; }
            // precision on integers = minimum digits (zero-padded)
            int iw = (prec >= 0) ? prec : width;
            char ip = (prec >= 0) ? '0' : pad;
            print_uint(ctx, (unsigned long)val, 10, iw, ip, 0);
            break;
        }
        case 'u': {
            unsigned long val = is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            int iw = (prec >= 0) ? prec : width;
            char ip = (prec >= 0) ? '0' : pad;
            print_uint(ctx, val, 10, iw, ip, 0);
            break;
        }
        case 'x': {
            unsigned long val = is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            int iw = (prec >= 0) ? prec : width;
            char ip = (prec >= 0) ? '0' : pad;
            print_uint(ctx, val, 16, iw, ip, 0);
            break;
        }
        case 'X': {
            unsigned long val = is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            int iw = (prec >= 0) ? prec : width;
            char ip = (prec >= 0) ? '0' : pad;
            print_uint(ctx, val, 16, iw, ip, 1);
            break;
        }
        case 'p': {
            unsigned long val = (unsigned long)va_arg(ap, void *);
            ctx_puts(ctx, "0x");
            print_uint(ctx, val, 16, 0, '0', 0);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            if (prec >= 0) {
                int i = 0;
                while (i < prec && s[i]) { ctx_putc(ctx, s[i]); i++; }
            } else {
                ctx_puts(ctx, s);
            }
            break;
        }
        case 'c':
            ctx_putc(ctx, (char)va_arg(ap, int));
            break;
        case '%':
            ctx_putc(ctx, '%');
            break;
        case '\0':
            goto done;
        default:
            ctx_putc(ctx, '%');
            ctx_putc(ctx, *fmt);
            break;
        }
        fmt++;
    }
done:
    return ctx->count;
}

// ---- Public printf family ----

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    struct print_ctx ctx = { buf, 0, size, -1, 0 };
    int ret = do_printf(&ctx, fmt, ap);
    if (buf && size > 0)
        buf[ctx.pos < size ? ctx.pos : size - 1] = '\0';
    return ret;
}

int snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return ret;
}

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
    char buf[2048];
    struct print_ctx ctx = { buf, 0, sizeof(buf), -1, 0 };
    int ret = do_printf(&ctx, fmt, ap);
    size_t n = ctx.pos < sizeof(buf) ? ctx.pos : sizeof(buf) - 1;
    if (n > 0)
        tc_write(f ? f->fd : 1, buf, n);
    return ret;
}

int fprintf(FILE *f, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int ret = vfprintf(f, fmt, ap);
    va_end(ap);
    return ret;
}

int printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int ret = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return ret;
}

int putchar(int c)
{
    char ch = (char)c;
    tc_write(1, &ch, 1);
    return c;
}

int puts(const char *s)
{
    // Write string + newline in two calls; each is a known length so
    // sys_write doesn't need to guess where the string ends.
    size_t len = 0;
    const char *p = s;
    while (*p++) len++;
    tc_write(1, s, len);
    char nl = '\n';
    tc_write(1, &nl, 1);
    return 0;
}

// ---- Minimal sscanf ----
// Doom only uses sscanf for simple integer parsing

int sscanf(const char *str, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int count = 0;

    while (*fmt && *str) {
        if (*fmt == '%') {
            fmt++;
            if (*fmt == 'd' || *fmt == 'i') {
                int *p = va_arg(ap, int *);
                int neg = 0, val = 0;
                while (*str == ' ') str++;
                if (*str == '-') { neg = 1; str++; }
                if (*str < '0' || *str > '9') break;
                while (*str >= '0' && *str <= '9') val = val * 10 + (*str++ - '0');
                *p = neg ? -val : val;
                count++;
                fmt++;
            } else if (*fmt == 'x') {
                unsigned int *p = va_arg(ap, unsigned int *);
                unsigned int val = 0;
                while (*str == ' ') str++;
                while (1) {
                    if (*str >= '0' && *str <= '9') val = val * 16 + (*str - '0');
                    else if (*str >= 'a' && *str <= 'f') val = val * 16 + (*str - 'a' + 10);
                    else if (*str >= 'A' && *str <= 'F') val = val * 16 + (*str - 'A' + 10);
                    else break;
                    str++;
                }
                *p = val;
                count++;
                fmt++;
            } else {
                break;
            }
        } else {
            if (*fmt == *str) { fmt++; str++; }
            else break;
        }
    }

    va_end(ap);
    return count;
}

// ---- File I/O ----

#define MAX_USER_FILES 8
static FILE _user_files[MAX_USER_FILES];
static int  _user_files_inuse[MAX_USER_FILES];

FILE *fopen(const char *path, const char *mode)
{
    int slot = -1;
    for (int i = 0; i < MAX_USER_FILES; i++) {
        if (!_user_files_inuse[i]) { slot = i; break; }
    }
    if (slot < 0) return NULL;

    // doom only reads WADs; always open read-only (O_RDONLY = 0)
    (void)mode;
    long fd = tc_open(path, 0);
    if (fd < 0) return NULL;

    _user_files[slot].fd    = (int)fd;
    _user_files[slot].eof   = 0;
    _user_files[slot].error = 0;
    _user_files_inuse[slot] = 1;
    return &_user_files[slot];
}

int fclose(FILE *f)
{
    if (!f || f == stdin || f == stdout || f == stderr) return 0;
    tc_close(f->fd);
    for (int i = 0; i < MAX_USER_FILES; i++) {
        if (&_user_files[i] == f) { _user_files_inuse[i] = 0; break; }
    }
    return 0;
}

size_t fread(void *buf, size_t size, size_t nmemb, FILE *f)
{
    if (!f || !buf || f->eof || f->error) return 0;
    size_t total = size * nmemb;
    if (total == 0) return 0;
    long n = tc_read_file(f->fd, buf, total);
    if (n < 0) { f->error = 1; return 0; }
    if (n == 0) { f->eof = 1; return 0; }
    return (size_t)n / size;
}

size_t fwrite(const void *buf, size_t size, size_t nmemb, FILE *f)
{
    if (f == stdout || f == stderr) {
        size_t total = size * nmemb;
        tc_write(f->fd, (const char *)buf, total);
        return nmemb;
    }
    return 0;
}

int fseek(FILE *f, long offset, int whence)
{
    if (!f) return -1;
    f->eof = 0;
    long r = tc_lseek(f->fd, offset, whence);
    return (r < 0) ? -1 : 0;
}

long ftell(FILE *f)
{
    if (!f) return -1;
    return (long)tc_lseek(f->fd, 0, 1); // SEEK_CUR = 1
}

int fflush(FILE *f)
{
    (void)f;
    return 0;
}
