#pragma once
#include "FCL_allocator.h"
#include "FCL_error.h"
#include "stdbool.h"
#include "stddef.h"
#include "stdint.h"

#if defined(__x86_64__) || defined(__aarch64__)
#include "string.h"
#endif

static inline void *FCL_allocator_malloc(FCL_Allocator *allocator, size_t size);
static inline void  FCL_allocator_free(FCL_Allocator *allocator, void *ptr);
static inline void *FCL_allocator_realloc(FCL_Allocator *allocator, void *ptr, size_t size);
static inline void *FCL_memcpy(void *restrict dst, const void *restrict src, const size_t numBytes);
static inline void *FCL_memset(void *restrict arr, char c, size_t numBytes);
static inline bool FCL_memcmp(const void *restrict a, const void *restrict b, size_t num_bytes);

static inline void *FCL_memcpy(void *restrict dst, const void *restrict src, const size_t numBytes)
{
#if defined(__riscv)
    FCL_ASSERT(dst, FCL_ERROR_NULLPTR);
    FCL_ASSERT(src, FCL_ERROR_NULLPTR);
    FCL_ASSERT(dst != src, FCL_ERROR_INVALID_ARGUMENT);

    for (size_t i = 0; i < numBytes; i++)
    {
        *(uint8_t *)dst = *(uint8_t *)src;
        dst++;
        src++;
    }
    return dst;
#elif defined(__x86_64__) || defined(__aarch64__)
    return memcpy(dst, src, numBytes);
#else
    FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    return NULL;
#endif
}

static inline void *FCL_memset(void *restrict arr, char c, size_t numBytes)
{
#if defined(__riscv)
    FCL_ASSERT(arr, FCL_ERROR_NULLPTR);

    uint8_t byte = (uint8_t)c;
    uint64_t pattern = byte;
    pattern |= pattern << 8;
    pattern |= pattern << 16;
    pattern |= pattern << 32;

    uint8_t *ptr = (uint8_t *)arr;

    while (numBytes > 0 && ((uintptr_t)ptr & 7)) {
        *ptr++ = byte;
        numBytes--;
    }

    uint64_t *ptr64 = (uint64_t *)ptr;
    while (numBytes >= sizeof(uint64_t)) {
        *ptr64++ = pattern;
        numBytes -= sizeof(uint64_t);
    }

    ptr = (uint8_t *)ptr64;
    while (numBytes--) {
        *ptr++ = byte;
    }

    return arr;
#elif defined(__x86_64__) || defined(__aarch64__)
    return memset(arr, c, numBytes);
#else
    FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    return NULL;
#endif
}

static inline bool FCL_memcmp(const void *restrict a, const void *restrict b, size_t num_bytes)
{
#if defined(__riscv)
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(b, FCL_ERROR_NULLPTR);
    FCL_ASSERT(a != b, FCL_ERROR_INVALID_ARGUMENT);

    for (size_t i = 0; i < num_bytes; i++)
    {
        if (*(uint8_t *)a != *(uint8_t *)b)
        {
            return false;
        }
        a++;
        b++;
    }
    return true;
#elif defined(__x86_64__) || defined(__aarch64__)
    return !memcmp(a, b, num_bytes);
#else
    FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    return NULL;
#endif
}