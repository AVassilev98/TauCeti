#pragma once
#include "FCL_error.h"
#include "stdint.h"

#define FCL_BIT_MASK_32(count) ((count) >= 32 ? ~0UL : ((1UL << (count)) - 1UL))
#define FCL_BIT_MASK_64(count) ((count) >= 64 ? ~0ULL : ((1ULL << (count)) - 1ULL))
#define FCL_BIT_SET(index) (1ULL << (index))
#define FCL_BIT_NSET(index) (BIT_MASK_64(64) ^ (1ULL << (index)))
#define FCL_NUM_BITS(type) (CHAR_BIT * sizeof(type))
#define FCL_ROUND_UP(val, alignment) ((((val) + (alignment) - 1ULL) / (alignment)) * (alignment)) 
#define FCL_ROUND_DOWN(val, alignment) (((val) / (alignment)) * (alignment)) 

#define FCL_MIN(a, b) ((a) < (b) ? (a) : (b))
#define FCL_MAX(a, b) ((b) < (a) ? (a) : (b))

static inline uint64_t FCL_ctz(uint64_t val)
{
    uint64_t trailingBits = 0;
    #if defined(__riscv)
        asm volatile("ctz %0, %1"
        : "=r" (trailingBits)
        : "r" (val));
    #elif defined(__x86_64__)
        return __builtin_ctzll(val);
    #else
    FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    #endif

    return trailingBits;
}

static inline uint64_t FCL_clz(uint64_t val)
{
    #if defined(__riscv)
        uint64_t leadingBits = 0;
        asm volatile("clz %0, %1"
        : "=r" (leadingBits)
        : "r" (val));
        return leadingBits;
    #elif defined(__x86_64__)
        return __builtin_clzll(val);
    #else
    FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    #endif
}