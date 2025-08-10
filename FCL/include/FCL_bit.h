#pragma once
#include "FCL_error.h"
#include "stdint.h"
#include "limits.h"

#define FCL_BIT_MASK_32(count) ((count) >= 32 ? UINT32_MAX : ((1UL << (count)) - 1UL))
#define FCL_BIT_MASK_64(count) ((count) >= 64 ? UINT64_MAX : ((1ULL << (count)) - 1ULL))
#define FCL_BIT_SET(index) (1ULL << (index))
#define FCL_BIT_NSET(index) (FCL_BIT_MASK_64(64) ^ (1ULL << (index)))
#define FCL_NUM_BITS(type) (CHAR_BIT * sizeof(type))
#define FCL_ROUND_UP(val, alignment) ((((val) + (alignment) - 1ULL) / (alignment)) * (alignment)) 
#define FCL_ROUND_DOWN(val, alignment) (((val) / (alignment)) * (alignment)) 

#define FCL_MIN(a, b) ((a) < (b) ? (a) : (b))
#define FCL_MAX(a, b) ((b) < (a) ? (a) : (b))

static inline uint64_t FCL_ctz(uint64_t val)
{
#if defined(__riscv) || defined(TEST_RISCV_IMPL)
    static const uint8_t DeBruijnMSB64table[] =
    {
        0 , 1 , 48, 2 , 57, 49, 28, 3 , 
        61, 58, 50, 42, 38, 29, 17, 4 , 
        62, 55, 59, 36, 53, 51, 43, 22, 
        45, 39, 33, 30, 24, 18, 12, 5 , 
        63, 47, 56, 27, 60, 41, 37, 16, 
        54, 35, 52, 21, 44, 32, 23, 11, 
        46, 26, 40, 15, 34, 20, 31, 10, 
        25, 14, 19, 9 , 13, 8 , 7 , 6 , 
    };
    const uint64_t DeBruijnMSB64multi = 0x03F79D71B4CB0A89ULL;
    uint8_t dbIdx = ((val & (-val)) * DeBruijnMSB64multi) >> 58;
    return DeBruijnMSB64table[dbIdx];
#else
    if (val == 0) { return 64; }
    return __builtin_ctzll(val);
#endif
}

static inline uint64_t FCL_clz(uint64_t val)
{
    #if defined(a)
        uint64_t leadingBits = 0;
        asm volatile("clz %0, %1"
        : "=r" (leadingBits)
        : "r" (val));
        return leadingBits;
    // #elif defined(__x86_64__)
    #else
        if (val == 0) { return 64; }
        return __builtin_clzll(val);
    // FCL_ASSERT(0, FCL_ERROR_NOT_SUPPORTED);
    #endif
}