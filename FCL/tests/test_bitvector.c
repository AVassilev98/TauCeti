#include "tests_common.h"
#include "FCL_macros.h"
#include "FCL_allocator.h"
#include <stdio.h>
#include <stdbool.h>

#include "FCL_bitvector.h"

static void expect_bit(FCL_BitVector *bv, size_t idx, bool expected) {
    bool v = false;
    FCL_ASSERT(FCL_bitvector_get(bv, idx, &v) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(v == expected, FCL_ERROR_GENERIC);
}

void test_bitvector_initialization() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 130);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(bv.capacity == 130, FCL_ERROR_GENERIC);
    for (size_t i = 0; i < 130; i++) {
        expect_bit(&bv, i, false);
    }
    FCL_ASSERT(FCL_bitvector_destroy(&bv) == FCL_OK, FCL_ERROR_GENERIC);
    printf("test_bitvector_initialization passed.\n");
}

void test_bitvector_set_get() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 100);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_bitvector_set(&bv, 0, true) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_set(&bv, 63, true) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_set(&bv, 64, true) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_set(&bv, 99, true) == FCL_OK, FCL_ERROR_GENERIC);

    expect_bit(&bv, 0, true);
    expect_bit(&bv, 63, true);
    expect_bit(&bv, 64, true);
    expect_bit(&bv, 99, true);

    FCL_ASSERT(FCL_bitvector_set(&bv, 63, false) == FCL_OK, FCL_ERROR_GENERIC);
    expect_bit(&bv, 63, false);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_set_get passed.\n");
}

void test_bitvector_set_range_single_word() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 64);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_bitvector_set_range(&bv, 10, 5, true) == FCL_OK, FCL_ERROR_GENERIC);
    for (size_t i = 0; i < 64; i++) {
        bool expected = (i >= 10 && i < 15);
        expect_bit(&bv, i, expected);
    }

    FCL_ASSERT(FCL_bitvector_set_range(&bv, 12, 2, false) == FCL_OK, FCL_ERROR_GENERIC);
    expect_bit(&bv, 12, false);
    expect_bit(&bv, 13, false);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_set_range_single_word passed.\n");
}

void test_bitvector_set_range_cross_words() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 200);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_bitvector_set_range(&bv, 60, 80, true) == FCL_OK, FCL_ERROR_GENERIC); /* 60..139 */
    for (size_t i = 0; i < 200; i++) {
        bool expected = (i >= 60 && i < 140);
        expect_bit(&bv, i, expected);
    }

    FCL_ASSERT(FCL_bitvector_set_range(&bv, 64, 64, false) == FCL_OK, FCL_ERROR_GENERIC); /* clear middle */
    for (size_t i = 0; i < 200; i++) {
        bool expected = (i >= 60 && i < 64) || (i >= 128 && i < 140);
        expect_bit(&bv, i, expected);
    }

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_set_range_cross_words passed.\n");
}

void test_bitvector_set_range_full_capacity() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 129);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_bitvector_set_range(&bv, 0, 129, true) == FCL_OK, FCL_ERROR_GENERIC);
    for (size_t i = 0; i < 129; i++) expect_bit(&bv, i, true);
    FCL_ASSERT(FCL_bitvector_set_range(&bv, 0, 129, false) == FCL_OK, FCL_ERROR_GENERIC);
    for (size_t i = 0; i < 129; i++) expect_bit(&bv, i, false);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_set_range_full_capacity passed.\n");
}

void test_bitvector_get_next_set_cleared() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 70);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    size_t idx = 0;
    FCL_ASSERT(FCL_bitvector_get_next_cleared(&bv, 0, &idx) == FCL_OK && idx == 0, FCL_ERROR_GENERIC);

    FCL_bitvector_set(&bv, 0, true);
    FCL_bitvector_set(&bv, 5, true);
    FCL_bitvector_set(&bv, 69, true);

    FCL_ASSERT(FCL_bitvector_get_next_set(&bv, 0, &idx) == FCL_OK && idx == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_next_set(&bv, 1, &idx) == FCL_OK && idx == 5, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_next_set(&bv, 6, &idx) == FCL_OK && idx == 69, FCL_ERROR_GENERIC);

    /* This call currently exposes a bug: should return NOT_FOUND, but returns OK with idx == capacity. */
    FCL_ASSERT(FCL_bitvector_get_next_cleared(&bv, 69, &idx) != FCL_OK, FCL_ERROR_GENERIC);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_get_next_set_cleared passed.\n");
}

void test_bitvector_get_prev_set_cleared() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 130);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);

    /* Prepare pattern */
    FCL_bitvector_set(&bv, 0, true);
    FCL_bitvector_set(&bv, 63, true);
    FCL_bitvector_set(&bv, 64, true);
    FCL_bitvector_set(&bv, 127, true);
    FCL_bitvector_set(&bv, 128, true);

    size_t idx = 0;
    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 1, &idx) == FCL_OK && idx == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 64, &idx) == FCL_OK && idx == 63, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 65, &idx) == FCL_OK && idx == 64, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 128, &idx) == FCL_OK && idx == 127, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 129, &idx) == FCL_OK && idx == 128, FCL_ERROR_GENERIC);

    /* Now invert all bits then clear specific ones to test cleared search */
    FCL_ASSERT(FCL_bitvector_set_range(&bv, 0, 130, true) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_bitvector_set(&bv, 0, false);
    FCL_bitvector_set(&bv, 63, false);
    FCL_bitvector_set(&bv, 64, false);
    FCL_bitvector_set(&bv, 127, false);
    FCL_bitvector_set(&bv, 128, false);

    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 1, &idx) == FCL_OK && idx == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 64, &idx) == FCL_OK && idx == 63, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 65, &idx) == FCL_OK && idx == 64, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 128, &idx) == FCL_OK && idx == 127, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 129, &idx) == FCL_OK && idx == 128, FCL_ERROR_GENERIC);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_get_prev_set_cleared passed.\n");
}

void test_bitvector_prev_not_found() {
    FCL_BitVector bv = {};
    FCL_bitvector_init(&g_genericAllocator, &bv, 50);
    FCL_ASSERT(&bv != NULL, FCL_ERROR_GENERIC);
    size_t idx = 0;

    FCL_ASSERT(FCL_bitvector_get_prev_set(&bv, 10, &idx) != FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_set_range(&bv, 0, 50, true) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_bitvector_get_prev_cleared(&bv, 10, &idx) != FCL_OK, FCL_ERROR_GENERIC);

    FCL_bitvector_destroy(&bv);
    printf("test_bitvector_prev_not_found passed.\n");
}

int main() {
    test_bitvector_initialization();
    test_bitvector_set_get();
    test_bitvector_set_range_single_word();
    test_bitvector_set_range_cross_words();
    test_bitvector_set_range_full_capacity();
    test_bitvector_get_next_set_cleared();
    test_bitvector_get_prev_set_cleared();
    test_bitvector_prev_not_found();
    printf("All bitvector tests completed.\n");
    return 0;
}
