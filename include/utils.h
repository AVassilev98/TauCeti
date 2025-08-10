#pragma once
#include "stdint.h"
#include "kerneldef.h"
#include "stddef.h"
#include "stdarg.h"
#include "stdbool.h"
#include "regutils.h"
#include "printf.h"

#define PAGE_RND_UP(addr) ((((uint64_t)addr + PAGE_SZ - 1) / PAGE_SZ) * PAGE_SZ) 
#define PAGE_RND_DWN(addr) ((((uint64_t)addr) / PAGE_SZ) * PAGE_SZ)
#define NUM_ELEMS(arr) (sizeof(arr) / sizeof(arr[0]))

#define CHECK_OR_RETURN_VAL(cond, ret, ...)             \
    do {                                                \
        if (!(cond)) {                                  \
            printf("%s:%d (%s): ",                      \
                   __FILE__, __LINE__, __func__);   \
            printf(__VA_ARGS__);                        \
            return ret;                                 \
        }                                               \
    } while (0)

#define CHECK_OR_RETURN(cond, ...)                      \
    do {                                                \
        if (!(cond)) {                                  \
            printf("%s:%d (%s): ",                      \
                   __FILE__, __LINE__, __func__);   \
            printf(__VA_ARGS__);                        \
            return;                                     \
        }                                               \
    } while (0)

#define CHECK_OK_OR_RETURN(expr, ...)                     \
    do {                                                  \
        TCStatus _status = (expr);                        \
        if (_status != STATUS_OK) {                       \
            printf("%s:%d (%s): ",                        \
                   __FILE__, __LINE__, __func__);     \
            printf(__VA_ARGS__);                          \
            return _status;                               \
        }                                                 \
    } while (0)

#define CHECK_OR_BREAK(cond, ...)                        \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("%s:%d (%s): ",                       \
                   __FILE__, __LINE__, __func__);    \
            printf(__VA_ARGS__);                         \
            break;                                       \
        }                                                \
    } while (0)

#define CHECK_OR_CONTINUE(cond, ...)                     \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("%s:%d (%s): ",                       \
                   __FILE__, __LINE__, __func__);    \
            printf(__VA_ARGS__);                         \
            continue;                                    \
        }                                                \
    } while (0)

#define CHECK_OR_GOTO(cond, label, ...)                  \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("%s:%d (%s): ",                       \
                   __FILE__, __LINE__, __func__);    \
            printf(__VA_ARGS__);                         \
            goto label;                                  \
        }                                                \
    } while (0)
#define CHECK_OK_OR_BREAK(cond, ...) CHECK_OR_BREAK(cond == STATUS_OK, __VA_ARGS__)
#define CHECK_OK_OR_CONTINUE(cond, ...) CHECK_OR_CONTINUE(cond == STATUS_OK, __VA_ARGS__)
#define CHECK_OK_OR_GOTO(statusVar, expr, label, ...)    \
    do {                                                 \
        statusVar = expr;                                \
        if (status != STATUS_OK) {                       \
            printf("%s:%d (%s): ",                       \
                   __FILE__, __LINE__, __func__);        \
            printf(__VA_ARGS__);                         \
            goto label;                                  \
        }                                                \
    } while (0)


#define ASSERT(cond, errorCode) do {                                    \
    if (!(cond))                                                        \
    {                                                                   \
        printf("%s:%d - %s: Condition %s failed with error code %x\n",  \
            __FILE__, __LINE__, __func__, STRINGIFY(cond), errorCode);  \
        asm volatile("wfi");                                            \
    }                                                                   \
} while(0);
#define ROUND_UP(num, alignment) (((num + alignment - 1) / alignment) * alignment)

uint8_t getHartID();
void printMemLayout();

void endianB2L_64(uint64_t *out, uint64_t *in, size_t count);
void endianB2L_32(uint32_t *out, uint32_t *in, size_t count);
void endianB2L_16(uint16_t *out, uint16_t *in, size_t count);

#define max(a,b) \
    ({ __typeof__ (a) _a = (a); \
        __typeof__ (b) _b = (b);\
        _a > _b ? _a : _b; })
#define min(a,b) \
    ({ __typeof__ (a) _a = (a); \
        __typeof__ (b) _b = (b);\
        _a > _b ? _b : _a; })

int strcmp(const char *, const char *);
uint64_t hexStrToUint(char *str);

typedef enum TCStatus
{
    STATUS_OK,
    STATUS_INVALID_ARG,
    STATUS_NO_MAPPING,
    STATUS_UNSUPPORTED,
    STATUS_INVALID_STATE,
    STATUS_BAD_ALLOC,
    STATUS_RESOURCE_UNAVAILABLE,
    STATUS_NOT_FOUND,
} TCStatus;