#include "tests_common.h"
#include "FCL_allocator.h"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "FCL_hashmap_utils.h"

/* ---- LRU type configuration ---- */
static uint64_t lru_hash_u64(const uint64_t *k) { return FCL_knuth_hash(*k); }
static bool     lru_eq_u64  (const uint64_t *a, const uint64_t *b) { return *a == *b; }

#define FCL_LRU_KEY_TYPE       uint64_t
#define FCL_LRU_VALUE_TYPE     uint64_t
#define FCL_LRU_HASH_FUNC      lru_hash_u64
#define FCL_LRU_EQUALITY_FUNC  lru_eq_u64
#include "FCL_LRU.h"

/* If hashmap for (uint64_t -> LRUIterator) is not instantiated elsewhere,
   uncomment the block below to instantiate it here. */
/*
#undef FCL_HASHMAP_H
#define FCL_HASH_MAP_KEY_TYPE       FCL_LRU_KEY_TYPE
#define FCL_HASH_MAP_VALUE_TYPE     FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRUIterator) // same as FCL_uint64_t_uint64_t_LRUIterator
#define FCL_HASH_MAP_HASH_FUNC      FCL_LRU_HASH_FUNC
#define FCL_HASH_MAP_EQUALITY_FUNC  FCL_LRU_EQUALITY_FUNC
#define FCL_HASH_MAP_IMPL
#include "FCL_hashmap.h"
*/

/* ---- Name short-hands (portable across your macro system) ---- */
#define LRU_T           FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU)
#define LRU_INIT        FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_init)
#define LRU_GET         FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_get)
#define LRU_PUT         FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_put)
#define LRU_IT_BEGIN    FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_begin)
#define LRU_IT_END      FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_end)
#define LRU_IT_NEXT     FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_next)
#define LRU_IT_GET      FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_get)
#define LRU_IT_EQ       FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_eq)

/* ---- Helpers ---- */
static void expect_get_ok(LRU_T *lru, uint64_t k, uint64_t expect_val) {
    FCL_uint64_t_uint64_t_LRUNode *node = NULL;
    FCL_ASSERT(LRU_GET(lru, &k, &node) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(node != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(node->key == k, FCL_ERROR_GENERIC);
    FCL_ASSERT(node->val == expect_val, FCL_ERROR_GENERIC);
}
static void expect_get_not_found(LRU_T *lru, uint64_t k) {
    FCL_uint64_t_uint64_t_LRUNode *node = NULL;
    FCL_ASSERT(LRU_GET(lru, &k, &node) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);
}

/* ---- Tests ---- */

static void test_init() {
    LRU_T cache;
    FCL_ASSERT(LRU_INIT(&cache, &g_genericAllocator, 3) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(cache.capacity == 3, FCL_ERROR_GENERIC);
    FCL_ASSERT(cache.size == 0, FCL_ERROR_GENERIC);
    printf("test_init passed.\n");
}

static void test_put_get_basic() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 2);
    uint64_t k=1,v=10;
    FCL_ASSERT(LRU_PUT(&cache, &k, &v) == FCL_OK, FCL_ERROR_GENERIC);
    expect_get_ok(&cache, 1, 10);
    FCL_ASSERT(cache.size == 1, FCL_ERROR_GENERIC);
    printf("test_put_get_basic passed.\n");
}

static void test_get_promotes_to_mru() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 3);
    uint64_t k1=1,v1=10,k2=2,v2=20,k3=3,v3=30;
    LRU_PUT(&cache,&k1,&v1);
    LRU_PUT(&cache,&k2,&v2);
    LRU_PUT(&cache,&k3,&v3);

    /* Access k2 -> becomes MRU (tail) */
    expect_get_ok(&cache, 2, 20);

    /* Verify tail is k2 via iterator */
    FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(&cache);
    FCL_uint64_t_uint64_t_LRUIterator end = LRU_IT_END(&cache);
    uint64_t first = LRU_IT_GET(it)->key;                 /* LRU (head) */
    while (!LRU_IT_EQ(it, end)) it = LRU_IT_NEXT(it);
    /* it == end; to get tail, iterate again to last */
    it = LRU_IT_BEGIN(&cache);
    uint64_t tail_key = first;
    while (!LRU_IT_EQ(it, end)) { tail_key = LRU_IT_GET(it)->key; it = LRU_IT_NEXT(it); }
    FCL_ASSERT(tail_key == 2, FCL_ERROR_GENERIC);

    printf("test_get_promotes_to_mru passed.\n");
}

static void test_overwrite_does_not_increase_size() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 3);
    uint64_t k=5,v1=50,v2=77;
    LRU_PUT(&cache,&k,&v1);
    size_t before = cache.size;
    LRU_PUT(&cache,&k,&v2);            /* update existing (PUT does GET internally; also promotes to MRU) */
    FCL_ASSERT(cache.size == before, FCL_ERROR_GENERIC);
    expect_get_ok(&cache, 5, 77);
    printf("test_overwrite_does_not_increase_size passed.\n");
}

static void test_evict_basic() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 2);
    uint64_t k1=1,v1=10,k2=2,v2=20,k3=3,v3=30;
    LRU_PUT(&cache,&k1,&v1);
    LRU_PUT(&cache,&k2,&v2);
    /* Next put should evict LRU (k1) */
    LRU_PUT(&cache,&k3,&v3);

    expect_get_not_found(&cache, 1);
    expect_get_ok(&cache, 2, 20);
    expect_get_ok(&cache, 3, 30);
    FCL_ASSERT(cache.size == 2, FCL_ERROR_GENERIC);
    printf("test_evict_basic passed.\n");
}

static void test_evict_respects_recent_access() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 2);
    uint64_t k1=1,v1=10,k2=2,v2=20,k3=3,v3=30;
    LRU_PUT(&cache,&k1,&v1);
    LRU_PUT(&cache,&k2,&v2);
    /* Touch k1 -> k1 becomes MRU; k2 becomes LRU */
    expect_get_ok(&cache, 1, 10);
    LRU_PUT(&cache,&k3,&v3);           /* should evict k2 */

    expect_get_ok(&cache, 1, 10);
    expect_get_not_found(&cache, 2);
    expect_get_ok(&cache, 3, 30);
    printf("test_evict_respects_recent_access passed.\n");
}

static void test_capacity_never_exceeded() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 8);
    for (uint64_t i=0;i<100;i++) {
        uint64_t val = i+1000;
        LRU_PUT(&cache,&i,&val);
        FCL_ASSERT(cache.size <= cache.capacity, FCL_ERROR_GENERIC);
    }
    FCL_ASSERT(cache.size == cache.capacity, FCL_ERROR_GENERIC);
    /* Only last 8 keys should remain */
    for (uint64_t i=0;i<92;i++) expect_get_not_found(&cache, i);
    for (uint64_t i=92;i<100;i++) expect_get_ok(&cache, i, i+1000);
    printf("test_capacity_never_exceeded passed.\n");
}

static void test_iterator_order() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 3);
    uint64_t k1=1,v1=10,k2=2,v2=20,k3=3,v3=30;
    LRU_PUT(&cache,&k1,&v1);           /* order: [1] */
    LRU_PUT(&cache,&k2,&v2);           /* [1,2] */
    LRU_PUT(&cache,&k3,&v3);           /* [1,2,3] */
    expect_get_ok(&cache, 2, 20);      /* [1,3,2] (2 promoted to MRU) */

    uint64_t order[3]; size_t idx=0;
    FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(&cache);
    FCL_uint64_t_uint64_t_LRUIterator end = LRU_IT_END(&cache);
    while (!LRU_IT_EQ(it, end)) {
        order[idx++] = LRU_IT_GET(it)->key;
        it = LRU_IT_NEXT(it);
    }
    FCL_ASSERT(idx == 3, FCL_ERROR_GENERIC);
    FCL_ASSERT(order[0]==1 && order[1]==3 && order[2]==2, FCL_ERROR_GENERIC);
    printf("test_iterator_order passed.\n");
}

static void test_error_cases() {
    LRU_T cache; LRU_INIT(&cache, &g_genericAllocator, 2);
    FCL_uint64_t_uint64_t_LRUNode *out = NULL;

    /* GET missing */
    FCL_ASSERT(LRU_GET(&cache, &(uint64_t){42}, &out) == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);

    /* GET with NULL key should be INVALID_ARGUMENT */
    FCL_Error e = LRU_GET(&cache, NULL, &out);
    FCL_ASSERT(e == FCL_ERROR_INVALID_ARGUMENT, FCL_ERROR_GENERIC);

    /* PUT with NULL key should be INVALID_ARGUMENT */
    e = LRU_PUT(&cache, NULL, &(uint64_t){1});
    FCL_ASSERT(e == FCL_ERROR_INVALID_ARGUMENT, FCL_ERROR_GENERIC);

    printf("test_error_cases passed.\n");
}

int main(void) {
    test_init();
    test_put_get_basic();
    test_get_promotes_to_mru();
    test_overwrite_does_not_increase_size();
    test_evict_basic();
    test_evict_respects_recent_access();
    test_capacity_never_exceeded();
    test_iterator_order();
    test_error_cases();
    
    printf("All LRU tests passed\n");
    return 0;
}
