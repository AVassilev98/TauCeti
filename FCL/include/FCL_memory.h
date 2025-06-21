#pragma once
#include "FCL_allocator.h"
#include "FCL_error.h"
#include "stdbool.h"
#include "stddef.h"
#include "stdint.h"

static inline void *FCL_malloc(FCL_Allocator *allocator, size_t size);
static inline void  FCL_free(FCL_Allocator *allocator, void *ptr);
static inline void *FCL_realloc(FCL_Allocator *allocator, void *ptr, size_t size);
static inline void *FCL_memcpy(void *restrict dst, const void *restrict src, const size_t numBytes);
static inline void *FCL_memset(void *restrict arr, char c, size_t numBytes);
static inline bool FCL_memcmp(const void *restrict a, const void *restrict b, size_t num_bytes);

static inline void *FCL_malloc(FCL_Allocator *allocator, size_t size)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    return allocator->FCL_allocator_malloc(allocator->context, size);
}

static inline void FCL_free(FCL_Allocator *allocator, void *ptr)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ptr != NULL, FCL_ERROR_NULLPTR);
    allocator->FCL_allocator_free(allocator->context, ptr);
}

static inline void *FCL_realloc(FCL_Allocator *allocator, void *ptr, size_t size)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ptr != NULL, FCL_ERROR_NULLPTR);
    return allocator->FCL_allocator_realloc(allocator->context, ptr, size);
}

static inline void *FCL_memcpy(void *restrict dst, const void *restrict src, const size_t numBytes)
{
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
}

static inline void *FCL_memset(void *restrict arr, char c, size_t numBytes)
{
    FCL_ASSERT(arr, FCL_ERROR_NULLPTR);
    for (size_t i = 0; i < numBytes; i++)
    {
        *(uint8_t *)arr = c;
    }
    return arr;
}

static inline bool FCL_memcmp(const void *restrict a, const void *restrict b, size_t num_bytes)
{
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
}