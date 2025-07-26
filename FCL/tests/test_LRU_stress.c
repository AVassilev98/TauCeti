#include "tests_common.h"
#include "FCL_allocator.h"
#include <stdio.h>
#include <stdint.h>
#include "FCL_hashmap_utils.h"

/* ---------------- Config ---------------- */
#ifndef STRESS_CAP
#define STRESS_CAP   256        /* LRU capacity */
#endif
#ifndef STRESS_OPS
#define STRESS_OPS   200000     /* number of random ops */
#endif
#ifndef KEY_SPACE
#define KEY_SPACE    (STRESS_CAP * 8)   /* choose > capacity to force evictions */
#endif

/* -------------- LRU wiring -------------- */
static uint64_t lru_hash_u64(const uint64_t *k) { return FCL_knuth_hash(*k); }
static bool     lru_eq_u64  (const uint64_t *a, const uint64_t *b) { return *a == *b; }

#define FCL_LRU_KEY_TYPE       uint64_t
#define FCL_LRU_VALUE_TYPE     uint64_t
#define FCL_LRU_HASH_FUNC      lru_hash_u64
#define FCL_LRU_EQUALITY_FUNC  lru_eq_u64
#include "FCL_LRU.h"

/* Short-hands for macro-generated names */
#define LRU_T           FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU)
#define LRU_INIT        FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_init)
#define LRU_PUT         FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_put)  /* requires your LRU macro to be fixed */
#define LRU_GET         FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_get)
#define LRU_IT_BEGIN    FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_begin)
#define LRU_IT_END      FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_end)
#define LRU_IT_NEXT     FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_next)
#define LRU_IT_EQ       FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_eq)
#define LRU_IT_GET      FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_get)

/* Node type exposed by your LRU header */
#define LRU_NODE        FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRUNode)

/* ------------ Simple RNG (xorshift64) ------------ */
static uint64_t rng_state = 0x9E3779B97F4A7C15ull;
static inline uint64_t xrng(void) {
    uint64_t x = rng_state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    return (rng_state = x);
}

/* Track latest value written per key (for validation on GET hits) */
static uint64_t expected_val[KEY_SPACE];
static uint8_t  ever_put[KEY_SPACE];

/* ---- Consistency check (does not change final order) ----
   If cache is full, traverse from head->tail and:
   - confirm we see exactly capacity nodes,
   - confirm no duplicate keys,
   - confirm each key can be GET’d and has the expected value,
   - confirm size/capacity invariants.
   Calling GET on each key will rotate it to MRU, but after a full sweep
   the order returns to its original sequence. */
static void check_full_consistency(LRU_T *cache) {
    FCL_ASSERT(cache->size <= cache->capacity, FCL_ERROR_GENERIC);

    if (cache->size < cache->capacity) return; /* only check deep invariants when full */

    uint64_t keys[STRESS_CAP];
    size_t   n = 0;

    for (FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(cache), end = LRU_IT_END(cache);
         !LRU_IT_EQ(it, end);
         it = LRU_IT_NEXT(it))
    {
        LRU_NODE *nd = LRU_IT_GET(it);
        keys[n++] = nd->key;
        FCL_ASSERT(n <= cache->capacity, FCL_ERROR_GENERIC);
    }
    FCL_ASSERT(n == cache->capacity, FCL_ERROR_GENERIC);

    /* no duplicates (O(n^2) is fine for test sizes) */
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            FCL_ASSERT(keys[i] != keys[j], FCL_ERROR_GENERIC);
        }
    }

    /* each key should be retrievable and have the last written value */
    for (size_t i = 0; i < n; ++i) {
        LRU_NODE *out = NULL;
        FCL_ASSERT(LRU_GET(cache, &keys[i], &out) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(out && out->key == keys[i], FCL_ERROR_GENERIC);
        FCL_ASSERT(ever_put[keys[i] % KEY_SPACE], FCL_ERROR_GENERIC);
        FCL_ASSERT(out->val == expected_val[keys[i] % KEY_SPACE], FCL_ERROR_GENERIC);
    }

    FCL_ASSERT(cache->size == cache->capacity, FCL_ERROR_GENERIC);
}

/* ------- Deterministic thrash: predictable eviction ------- */
static void test_deterministic_thrash(void) {
    LRU_T cache; FCL_ASSERT(LRU_INIT(&cache, &g_genericAllocator, STRESS_CAP) == FCL_OK, FCL_ERROR_GENERIC);

    /* Fill with 0..C-1 (values = key ^ 0xA5) */
    for (uint64_t k = 0; k < STRESS_CAP; ++k) {
        uint64_t v = (k ^ 0xA5u);
        expected_val[k] = v; ever_put[k] = 1;
        FCL_ASSERT(LRU_PUT(&cache, &k, &v) == FCL_OK, FCL_ERROR_GENERIC);
    }
    check_full_consistency(&cache);

    /* Insert C..2C-1; now present set must be C..2C-1 in LRU->MRU order */
    for (uint64_t k = STRESS_CAP; k < 2ull*STRESS_CAP; ++k) {
        uint64_t v = (k ^ 0x5Au);
        expected_val[k % KEY_SPACE] = v; ever_put[k % KEY_SPACE] = 1;
        FCL_ASSERT(LRU_PUT(&cache, &k, &v) == FCL_OK, FCL_ERROR_GENERIC);
    }

    /* Verify LRU list is exactly [C..2C-1] from head..tail */
    size_t idx = 0;
    for (FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(&cache), end = LRU_IT_END(&cache);
         !LRU_IT_EQ(it, end);
         it = LRU_IT_NEXT(it))
    {
        LRU_NODE *nd = LRU_IT_GET(it);
        uint64_t expect = (uint64_t)STRESS_CAP + idx;
        FCL_ASSERT(nd->key == expect, FCL_ERROR_GENERIC);
        FCL_ASSERT(nd->val == expected_val[expect % KEY_SPACE], FCL_ERROR_GENERIC);
        ++idx;
    }
    FCL_ASSERT(idx == STRESS_CAP, FCL_ERROR_GENERIC);

    printf("deterministic_thrash passed.\n");
}

/* ------- Promotion rotation: accessing all keys preserves order ------- */
static void test_promotion_rotation(void) {
    LRU_T cache; FCL_ASSERT(LRU_INIT(&cache, &g_genericAllocator, STRESS_CAP) == FCL_OK, FCL_ERROR_GENERIC);

    for (uint64_t k = 0; k < STRESS_CAP; ++k) {
        uint64_t v = k + 1000;
        expected_val[k % KEY_SPACE] = v; ever_put[k % KEY_SPACE] = 1;
        FCL_ASSERT(LRU_PUT(&cache, &k, &v) == FCL_OK, FCL_ERROR_GENERIC);
    }

    /* Snapshot initial order */
    uint64_t snap[STRESS_CAP]; size_t n = 0;
    for (FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(&cache), end = LRU_IT_END(&cache);
         !LRU_IT_EQ(it, end);
         it = LRU_IT_NEXT(it)) snap[n++] = LRU_IT_GET(it)->key;
    FCL_ASSERT(n == STRESS_CAP, FCL_ERROR_GENERIC);

    /* GET each from head->tail; after a full sweep, order should be unchanged */
    for (size_t i = 0; i < n; ++i) {
        LRU_NODE *out = NULL;
        FCL_ASSERT(LRU_GET(&cache, &snap[i], &out) == FCL_OK, FCL_ERROR_GENERIC);
        FCL_ASSERT(out->key == snap[i], FCL_ERROR_GENERIC);
    }

    size_t i = 0;
    for (FCL_uint64_t_uint64_t_LRUIterator it = LRU_IT_BEGIN(&cache), end = LRU_IT_END(&cache);
         !LRU_IT_EQ(it, end);
         it = LRU_IT_NEXT(it), ++i)
    {
        FCL_ASSERT(LRU_IT_GET(it)->key == snap[i], FCL_ERROR_GENERIC);
    }

    printf("promotion_rotation passed.\n");
}

/* --------------- Random stress --------------- */
static void test_random_stress(void) {
    LRU_T cache; FCL_ASSERT(LRU_INIT(&cache, &g_genericAllocator, STRESS_CAP) == FCL_OK, FCL_ERROR_GENERIC);

    /* Clear trackers */
    for (size_t i = 0; i < KEY_SPACE; ++i) { ever_put[i] = 0; expected_val[i] = 0; }

    for (size_t op = 1; op <= STRESS_OPS; ++op) {
        uint64_t key = xrng() % KEY_SPACE;
        uint64_t coin = xrng() & 0xFF;                 /* ~65% GET, 35% PUT */
        if (coin < 166) {
            /* PUT */
            uint64_t val = (key * 0x9E3779B185EBCA87ull) ^ (uint64_t)op;
            expected_val[key] = val; ever_put[key] = 1;
            FCL_ASSERT(LRU_PUT(&cache, &key, &val) == FCL_OK, FCL_ERROR_GENERIC);

            /* Immediate read-back should succeed */
            LRU_NODE *out = NULL;
            FCL_ASSERT(LRU_GET(&cache, &key, &out) == FCL_OK, FCL_ERROR_GENERIC);
            FCL_ASSERT(out && out->key == key && out->val == val, FCL_ERROR_GENERIC);
        } else {
            /* GET */
            LRU_NODE *out = NULL;
            FCL_Error st = LRU_GET(&cache, &key, &out);
            if (st == FCL_OK) {
                FCL_ASSERT(out && out->key == key, FCL_ERROR_GENERIC);
                /* If we ever PUT this key, value must match last write */
                if (ever_put[key]) {
                    FCL_ASSERT(out->val == expected_val[key], FCL_ERROR_GENERIC);
                }
            } else {
                FCL_ASSERT(st == FCL_ERROR_NOT_FOUND, FCL_ERROR_GENERIC);
            }
        }

        /* Invariants */
        FCL_ASSERT(cache.size <= cache.capacity, FCL_ERROR_GENERIC);

        /* Periodic deep check when full */
        if ((op & 0xFFF) == 0) {
            check_full_consistency(&cache);
        }
    }

    /* Final full consistency (if full) */
    check_full_consistency(&cache);

    printf("random_stress passed (%d ops, cap=%d, key_space=%d).\n",
           (int)STRESS_OPS, (int)STRESS_CAP, (int)KEY_SPACE);
}

/* -------------------- main -------------------- */
int main(void) {
    test_deterministic_thrash();
    test_promotion_rotation();
    test_random_stress();
    printf("LRU stress tests finished.\n");
    return 0;
}