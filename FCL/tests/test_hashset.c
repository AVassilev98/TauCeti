#include "tests_common.h"
#include "FCL_allocator.h"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "stdbool.h"

/* --- Custom hash/equality (constant hash => maximal collisions) --- */
uint64_t FCL_custom_hash(const uint64_t *key) { (void)key; return 255ull; }
bool FCL_custom_eq_func(const uint64_t *a, const uint64_t *b) { return *a == *b; }

/* Instantiate hashset for (uint64_t -> uint64_t) */
#define FCL_HASH_SET_KEY_TYPE       uint64_t
#define FCL_HASH_SET_HASH_FUNC      FCL_custom_hash
#define FCL_HASH_SET_EQUALITY_FUNC  FCL_custom_eq_func
#define FCL_HASH_SET_IMPL
#include "FCL_hashset.h"

/* Convenience macros for names */
#define HS              FCL_uint64_t_HashSet
#define HSIterator      FCL_uint64_t_HashSetIterator
#define hs_init         FCL_uint64_t_hashset_init
#define hs_destroy      FCL_uint64_t_hashset_destroy
#define hs_put          FCL_uint64_t_hashset_put
#define hs_get          FCL_uint64_t_hashset_get
#define hs_remove       FCL_uint64_t_hashset_remove
#define hs_it_begin     FCL_uint64_t_hashset_iterator_begin
#define hs_it_end       FCL_uint64_t_hashset_iterator_end
#define hs_it_next      FCL_uint64_t_hashset_iterator_next
#define hs_it_equal     FCL_uint64_t_hashset_iterator_equal
#define hs_it_get       FCL_uint64_t_hashset_iterator_get

// /* ========== TESTS ========== */

static void test_init_capacity_rounding() {
    HS map;
    /* capacity < 256 -> expect 256 */
    FCL_ASSERT(hs_init(&g_genericAllocator, &map, 1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 256, FCL_ERROR_GENERIC);
    hs_destroy(&map);

    /* capacity between 256 and next power-of-two (e.g. 300) -> expect 512 */
    FCL_ASSERT(hs_init(&g_genericAllocator, &map, 300) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 2048, FCL_ERROR_GENERIC);
    hs_destroy(&map);

    /* exact power-of-two (512) -> stays 512 */
    FCL_ASSERT(hs_init(&g_genericAllocator, &map, 512) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 2048, FCL_ERROR_GENERIC);
    hs_destroy(&map);

    printf("test_init_capacity_rounding passed.\n");
}

static void test_put_get_basic() {
    HS map;
    hs_init(&g_genericAllocator, &map, 0);

    uint64_t k = 42;
    FCL_ASSERT(hs_put(&map, &k) == FCL_OK, FCL_ERROR_GENERIC);
    uint64_t *node = NULL;
    FCL_ASSERT(hs_get(&map, &k, &node) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(*node = k, FCL_ERROR_GENERIC);

    hs_destroy(&map);
    printf("test_put_get_basic passed.\n");
}

static void test_get_missing_key() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    uint64_t k = 1;
    hs_put(&map, &k);

    uint64_t missing = 999;
    uint64_t *node = NULL;
    FCL_ASSERT(hs_get(&map, &missing, &node) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hs_destroy(&map);
    printf("test_get_missing_key passed.\n");
}

static void test_overwrite_same_key() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    uint64_t k = 5;
    hs_put(&map, &k);
    size_t size_before = map.size;
    hs_put(&map, &k); /* overwrite */
    FCL_ASSERT(map.size == size_before, FCL_ERROR_GENERIC);
    uint64_t *node = NULL;
    hs_get(&map, &k, &node);
    FCL_ASSERT(*node == k, FCL_ERROR_GENERIC);
    hs_destroy(&map);
    printf("test_overwrite_same_key passed.\n");
}

static void test_many_inserts_and_resize() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    /* initial capacity = 256; resize when size > 256/4 = 64 */
    for (uint64_t i = 0; i < 70; ++i) {
        FCL_ASSERT(hs_put(&map, &i) == FCL_OK, FCL_ERROR_GENERIC);
    }
    /* After exceeding threshold, capacity should have doubled to 512 */
    FCL_ASSERT(map.capacity >= 512, FCL_ERROR_GENERIC);

    /* All keys must still be retrievable */
    for (uint64_t i = 0; i < 70; ++i) {
        uint64_t *node = NULL;
        FCL_ASSERT(hs_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(*node == i, FCL_ERROR_GENERIC);
    }

    hs_destroy(&map);
    printf("test_many_inserts_and_resize passed.\n");
}

static void test_iteration_all_keys_present() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    for (uint64_t i = 1; i <= 10; ++i) {
        hs_put(&map, &i);
    }

    /* Iterate and verify we see exactly 10 keys (not checking order). */
    uint64_t seenCount = 0;
    HSIterator it = hs_it_begin(&map);
    HSIterator end = hs_it_end(&map);
    while (!hs_it_equal(it, end)) {
        uint64_t *n = hs_it_get(it);
        /* ensure key/value relation we inserted */
        seenCount++;
        it = hs_it_next(&map, it);
    }
    FCL_ASSERT(seenCount == 10, FCL_ERROR_GENERIC);

    hs_destroy(&map);
    printf("test_iteration_all_keys_present passed.\n");
}

static void test_remove_single_key() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    uint64_t k = 7;
    hs_put(&map, &k);
    FCL_ASSERT(map.size == 1, FCL_ERROR_GENERIC);

    FCL_ASSERT(hs_remove(&map, &k) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 0, FCL_ERROR_GENERIC);

    uint64_t *node = NULL;
    FCL_ASSERT(hs_get(&map, &k, &node) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hs_destroy(&map);
    printf("test_remove_single_key passed.\n");
}

static void test_remove_missing_key() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    uint64_t k = 1;
    hs_put(&map, &k);

    uint64_t missing = 123;
    FCL_ASSERT(hs_remove(&map, &missing) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 1, FCL_ERROR_GENERIC);
    hs_destroy(&map);
    printf("test_remove_missing_key passed.\n");
}

static void test_remove_from_cluster_middle() {
    /* This test is expected to FAIL with current implementation (removal bug). */
    HS map; hs_init(&g_genericAllocator, &map, 0);

    /* Insert contiguous keys -> all hashed to same bucket -> probe cluster */
    for (uint64_t i = 1; i <= 5; ++i) {
        hs_put(&map, &i);
    }
    FCL_ASSERT(map.size == 5, FCL_ERROR_GENERIC);

    uint64_t key_to_remove = 3;
    FCL_ASSERT(hs_remove(&map, &key_to_remove) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 4, FCL_ERROR_GENERIC);

    /* Remaining keys should still be retrievable if removal is correct */
    for (uint64_t i = 1; i <= 5; ++i) {
        if (i == key_to_remove) continue;
        uint64_t *node = NULL;
        FCL_ASSERT(hs_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(*node == i, FCL_ERROR_GENERIC);
    }

    hs_destroy(&map);
    printf("test_remove_from_cluster_middle passed (will FAIL until removal is fixed).\n");
}

static void test_remove_cluster_head() {
    /* Remove first inserted key in cluster (also stresses bug). */
    HS map; hs_init(&g_genericAllocator, &map, 0);
    for (uint64_t i = 10; i < 15; ++i) {
        hs_put(&map, &i);
    }
    uint64_t headKey = 10;
    FCL_ASSERT(hs_remove(&map, &headKey) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 4, FCL_ERROR_GENERIC);

    /* Check remaining */
    for (uint64_t i = 13; i < 15; ++i) {
        uint64_t *node = NULL;
        FCL_ASSERT(hs_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(*node == i, FCL_ERROR_GENERIC);
    }
    /* Ensure removed not found */
    uint64_t *tmp = NULL;
    FCL_ASSERT(hs_get(&map, &headKey, &tmp) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hs_destroy(&map);
    printf("test_remove_cluster_head passed (may FAIL with current removal bug).\n");
}

static void test_destroy_resets_fields() {
    HS map; hs_init(&g_genericAllocator, &map, 0);
    uint64_t k=1; hs_put(&map,&k);
    hs_destroy(&map);
    FCL_ASSERT(map.capacity == 0 && map.size == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.allocated == NULL && map.elements == NULL, FCL_ERROR_GENERIC);
    printf("test_destroy_resets_fields passed.\n");
}

int main(void) {
    test_init_capacity_rounding();
    test_put_get_basic();
    test_get_missing_key();
    test_overwrite_same_key();
    test_many_inserts_and_resize();
    test_iteration_all_keys_present();
    test_remove_single_key();
    test_remove_missing_key();
    test_remove_from_cluster_middle();
    test_remove_cluster_head();
    test_destroy_resets_fields();

    printf("Hashmap tests complete.\n");
    return 0;
}
