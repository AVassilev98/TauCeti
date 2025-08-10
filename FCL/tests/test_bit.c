#include "FCL_macros.h"
#include "FCL_error.h"
#include "tests_common.h"
#include <stdint.h>
#include <stdio.h>
#include <assert.h>

#define TEST_RISCV_IMPL
#include "FCL_bit.h"

void test_bit_macros() {
    FCL_ASSERT(FCL_BIT_MASK_32(5) == 0x1F, FCL_ERROR_GENERIC);
    uint64_t v = UINT32_MAX;
    FCL_ASSERT(FCL_BIT_MASK_32(32) == 0xFFFFFFFFUL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_BIT_MASK_64(5) == 0x1F, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_BIT_MASK_64(64) == 0xFFFFFFFFFFFFFFFFULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_BIT_SET(3) == 0x8, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_BIT_NSET(3) == (0xFFFFFFFFFFFFFFFFULL ^ 0x8), FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_NUM_BITS(uint32_t) == 32, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_NUM_BITS(uint64_t) == 64, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_ROUND_UP(65, 64) == 128, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_ROUND_DOWN(65, 64) == 64, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_MIN(10, 20) == 10, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_MAX(10, 20) == 20, FCL_ERROR_GENERIC);

    printf("test_bit_macros passed.\n");
}

void test_ctz_and_clz() {
    FCL_ASSERT(FCL_ctz(0x10) == 4, FCL_ERROR_GENERIC);     // 000...10000 → 4 trailing zeros
    FCL_ASSERT(FCL_ctz(1) == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_ctz(0x8000000000000000ULL) == 63, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_clz(0x8000000000000000ULL) == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_clz(0x1) == 63, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_clz(0x10) == 59, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_clz(0x0) == 64, FCL_ERROR_GENERIC);

    printf("test_ctz_and_clz passed.\n");
}

int main() {
    test_bit_macros();
    test_ctz_and_clz();
    printf("All tests passed.\n");
    return 0;
}
