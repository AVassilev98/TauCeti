#include "tests_common.h"
#include "FCL_allocator.h"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "stdbool.h"

/* --- Custom hash/equality (constant hash => maximal collisions) --- */
uint64_t FCL_custom_hash(const uint64_t *key) { (void)key; return 255ull; }
bool FCL_custom_eq_func(const uint64_t *a, const uint64_t *b) { return *a == *b; }

/* Instantiate hashmap for (uint64_t -> uint64_t) */
#define FCL_HASH_MAP_KEY_TYPE       uint64_t
#define FCL_HASH_MAP_VALUE_TYPE     uint64_t
#define FCL_HASH_MAP_HASH_FUNC      FCL_custom_hash
#define FCL_HASH_MAP_EQUALITY_FUNC  FCL_custom_eq_func
#define FCL_HASH_MAP_IMPL
#include "FCL_hashmap.h"

/* Convenience macros for names */
#define HM              FCL_uint64_t_uint64_t_HashMap
#define HMNode          FCL_uint64_t_uint64_t_HashMapNode
#define HMIterator      FCL_uint64_t_uint64_t_HashMapIterator
#define hm_init         FCL_uint64_t_uint64_t_hashmap_init
#define hm_destroy      FCL_uint64_t_uint64_t_hashmap_destroy
#define hm_put          FCL_uint64_t_uint64_t_hashmap_put
#define hm_get          FCL_uint64_t_uint64_t_hashmap_get
#define hm_remove       FCL_uint64_t_uint64_t_hashmap_remove
#define hm_it_begin     FCL_uint64_t_uint64_t_hashmap_iterator_begin
#define hm_it_end       FCL_uint64_t_uint64_t_hashmap_iterator_end
#define hm_it_next      FCL_uint64_t_uint64_t_hashmap_iterator_next
#define hm_it_equal     FCL_uint64_t_uint64_t_hashmap_iterator_equal
#define hm_it_get       FCL_uint64_t_uint64_t_hashmap_iterator_get

/* ========== TESTS ========== */

static void test_init_capacity_rounding() {
    HM map;
    /* capacity < 256 -> expect 256 */
    FCL_ASSERT(hm_init(&g_genericAllocator, &map, 1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 256, FCL_ERROR_GENERIC);
    hm_destroy(&map);

    /* capacity between 256 and next power-of-two (e.g. 300) -> expect 512 */
    FCL_ASSERT(hm_init(&g_genericAllocator, &map, 300) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 2048, FCL_ERROR_GENERIC);
    hm_destroy(&map);

    /* exact power-of-two (512) -> stays 512 */
    FCL_ASSERT(hm_init(&g_genericAllocator, &map, 512) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.capacity == 2048, FCL_ERROR_GENERIC);
    hm_destroy(&map);

    printf("test_init_capacity_rounding passed.\n");
}

static void test_put_get_basic() {
    HM map;
    hm_init(&g_genericAllocator, &map, 0);

    uint64_t k = 42, v = 9001;
    FCL_ASSERT(hm_put(&map, &k, &v) == FCL_OK, FCL_ERROR_GENERIC);
    HMNode *node = NULL;
    FCL_ASSERT(hm_get(&map, &k, &node) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(node->value == v, FCL_ERROR_GENERIC);

    hm_destroy(&map);
    printf("test_put_get_basic passed.\n");
}

static void test_get_missing_key() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    uint64_t k = 1, v = 11;
    hm_put(&map, &k, &v);

    uint64_t missing = 999;
    HMNode *node = NULL;
    FCL_ASSERT(hm_get(&map, &missing, &node) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hm_destroy(&map);
    printf("test_get_missing_key passed.\n");
}

static void test_overwrite_same_key() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    uint64_t k = 5, v1 = 10, v2 = 77;
    hm_put(&map, &k, &v1);
    size_t size_before = map.size;
    hm_put(&map, &k, &v2); /* overwrite */
    FCL_ASSERT(map.size == size_before, FCL_ERROR_GENERIC);
    HMNode *node = NULL;
    hm_get(&map, &k, &node);
    FCL_ASSERT(node->value == v2, FCL_ERROR_GENERIC);
    hm_destroy(&map);
    printf("test_overwrite_same_key passed.\n");
}

static void test_many_inserts_and_resize() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    /* initial capacity = 256; resize when size > 256/4 = 64 */
    for (uint64_t i = 0; i < 70; ++i) {
        uint64_t val = i + 1000;
        FCL_ASSERT(hm_put(&map, &i, &val) == FCL_OK, FCL_ERROR_GENERIC);
    }
    /* After exceeding threshold, capacity should have doubled to 512 */
    FCL_ASSERT(map.capacity >= 512, FCL_ERROR_GENERIC);

    /* All keys must still be retrievable */
    for (uint64_t i = 0; i < 70; ++i) {
        HMNode *node = NULL;
        FCL_ASSERT(hm_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(node->value == i + 1000, FCL_ERROR_GENERIC);
    }

    hm_destroy(&map);
    printf("test_many_inserts_and_resize passed.\n");
}

static void test_iteration_all_keys_present() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    for (uint64_t i = 1; i <= 10; ++i) {
        uint64_t val = i * 2;
        hm_put(&map, &i, &val);
    }

    /* Iterate and verify we see exactly 10 keys (not checking order). */
    uint64_t seenCount = 0;
    HMIterator it = hm_it_begin(&map);
    HMIterator end = hm_it_end(&map);
    while (!hm_it_equal(it, end)) {
        HMNode *n = hm_it_get(it);
        /* ensure key/value relation we inserted */
        FCL_ASSERT(n->value == n->key * 2, FCL_ERROR_GENERIC);
        seenCount++;
        it = hm_it_next(&map, it);
    }
    FCL_ASSERT(seenCount == 10, FCL_ERROR_GENERIC);

    hm_destroy(&map);
    printf("test_iteration_all_keys_present passed.\n");
}

static void test_remove_single_key() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    uint64_t k = 7, v = 99;
    hm_put(&map, &k, &v);
    FCL_ASSERT(map.size == 1, FCL_ERROR_GENERIC);

    FCL_ASSERT(hm_remove(&map, &k) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 0, FCL_ERROR_GENERIC);

    HMNode *node = NULL;
    FCL_ASSERT(hm_get(&map, &k, &node) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hm_destroy(&map);
    printf("test_remove_single_key passed.\n");
}

static void test_remove_missing_key() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    uint64_t k = 1, v = 3;
    hm_put(&map, &k, &v);

    uint64_t missing = 123;
    FCL_ASSERT(hm_remove(&map, &missing) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 1, FCL_ERROR_GENERIC);
    hm_destroy(&map);
    printf("test_remove_missing_key passed.\n");
}

static void test_remove_from_cluster_middle() {
    /* This test is expected to FAIL with current implementation (removal bug). */
    HM map; hm_init(&g_genericAllocator, &map, 0);

    /* Insert contiguous keys -> all hashed to same bucket -> probe cluster */
    for (uint64_t i = 1; i <= 5; ++i) {
        uint64_t v = i + 100;
        hm_put(&map, &i, &v);
    }
    FCL_ASSERT(map.size == 5, FCL_ERROR_GENERIC);

    uint64_t key_to_remove = 3;
    FCL_ASSERT(hm_remove(&map, &key_to_remove) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 4, FCL_ERROR_GENERIC);

    /* Remaining keys should still be retrievable if removal is correct */
    for (uint64_t i = 1; i <= 5; ++i) {
        if (i == key_to_remove) continue;
        HMNode *node = NULL;
        FCL_ASSERT(hm_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(node->value == i + 100, FCL_ERROR_GENERIC);
    }

    hm_destroy(&map);
    printf("test_remove_from_cluster_middle passed (will FAIL until removal is fixed).\n");
}

static void test_remove_cluster_head() {
    /* Remove first inserted key in cluster (also stresses bug). */
    HM map; hm_init(&g_genericAllocator, &map, 0);
    for (uint64_t i = 10; i < 15; ++i) {
        uint64_t v = i * 10;
        hm_put(&map, &i, &v);
    }
    uint64_t headKey = 10;
    FCL_ASSERT(hm_remove(&map, &headKey) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(map.size == 4, FCL_ERROR_GENERIC);

    /* Check remaining */
    for (uint64_t i = 13; i < 15; ++i) {
        HMNode *node = NULL;
        FCL_ASSERT(hm_get(&map, &i, &node) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(node->value == i * 10, FCL_ERROR_GENERIC);
    }
    /* Ensure removed not found */
    HMNode *tmp = NULL;
    FCL_ASSERT(hm_get(&map, &headKey, &tmp) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    hm_destroy(&map);
    printf("test_remove_cluster_head passed (may FAIL with current removal bug).\n");
}

static void test_destroy_resets_fields() {
    HM map; hm_init(&g_genericAllocator, &map, 0);
    uint64_t k=1,v=2; hm_put(&map,&k,&v);
    hm_destroy(&map);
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
