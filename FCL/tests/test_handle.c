#include "tests_common.h"
#include <stdio.h>
#include <stdint.h>

#define FCL_HANDLE_TYPE uint64_t
#include "FCL_handle.h"

/* Shorthands for macro-generated names */
#define Handle                  FCL_uint64_t_Handle
#define HandleNode              FCL_uint64_t_HandleNode
#define handle_create           FCL_uint64_t_handle_create
#define handle_invalidate       FCL_uint64_t_handle_invalidate
#define handle_valid            FCL_uint64_t_handle_valid
#define handle_node_get         FCL_uint64_t_handle_node_get
#define handle_node_set         FCL_uint64_t_handle_node_set
#define handle_node_inval_all   FCL_uint64_t_handle_node_invalidate_all_handles
#define handle_node_reset_gen   FCL_uint64_t_handle_nodes_reset

static void init_nodes(HandleNode *nodes, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        nodes[i].generation = FCL_HANDLE_INITIAL_GENERATION;
        nodes[i].elem = (uint64_t)(0xA5A5A5A5A5A5A5A5ull ^ (uint64_t)i);
    }
}

static void test_create_get_set_basic(void) {
    enum { N = 8 };
    HandleNode nodes[N]; init_nodes(nodes, N);

    size_t idx = 3;
    Handle h = handle_create(nodes, idx);

    uint64_t *p = handle_node_get(nodes, h);
    FCL_ASSERT(p != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(*p == nodes[idx].elem, FCL_ERROR_GENERIC);

    uint64_t newv = 0x123456789ABCDEF0ull;
    FCL_ASSERT(handle_node_set(nodes, h, &newv) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(nodes[idx].elem == newv, FCL_ERROR_GENERIC);

    printf("test_create_get_set_basic passed.\n");
}

static void test_handle_invalidate_only(void) {
    enum { N = 4 };
    HandleNode nodes[N]; init_nodes(nodes, N);

    size_t idx = 2;
    Handle h = handle_create(nodes, idx);
    handle_invalidate(&h);

    FCL_ASSERT(!handle_valid(h, &nodes[idx]), FCL_ERROR_GENERIC);
    FCL_ASSERT(handle_node_get(nodes, h) == NULL, FCL_ERROR_GENERIC);
    uint64_t v = 7;
    FCL_ASSERT(handle_node_set(nodes, h, &v) == FCL_ERROR_INVALID_ARGUMENT, FCL_ERROR_GENERIC);

    /* Fresh handle is valid again */
    Handle h2 = handle_create(nodes, idx);
    FCL_ASSERT(handle_valid(h2, &nodes[idx]), FCL_ERROR_GENERIC);
    printf("test_handle_invalidate_only passed.\n");
}

static void test_node_invalidate_all_handles(void) {
    enum { N = 3 };
    HandleNode nodes[N]; init_nodes(nodes, N);

    size_t idx = 1;
    Handle h1 = handle_create(nodes, idx);
    Handle h2 = handle_create(nodes, idx);

    /* Invalidate all handles to this node by bumping generation */
    (void)handle_node_inval_all(&nodes[idx]);

    FCL_ASSERT(!handle_valid(h1, &nodes[idx]), FCL_ERROR_GENERIC);
    FCL_ASSERT(!handle_valid(h2, &nodes[idx]), FCL_ERROR_GENERIC);
    FCL_ASSERT(handle_node_get(nodes, h1) == NULL, FCL_ERROR_GENERIC);

    /* New handle should be valid under the new generation */
    Handle h3 = handle_create(nodes, idx);
    FCL_ASSERT(handle_valid(h3, &nodes[idx]), FCL_ERROR_GENERIC);
    printf("test_node_invalidate_all_handles passed.\n");
}

static void test_node_reset_generation(void) {
    enum { N = 2 };
    HandleNode nodes[N]; init_nodes(nodes, N);
    size_t idx = 0;

    /* Change gen away from initial, then reset */
    (void)handle_node_inval_all(&nodes[idx]); /* gen++ */
    FCL_ASSERT(nodes[idx].generation != FCL_HANDLE_INITIAL_GENERATION, FCL_ERROR_GENERIC);

    (void)handle_node_reset_gen(&nodes[idx]);
    FCL_ASSERT(nodes[idx].generation == FCL_HANDLE_INITIAL_GENERATION, FCL_ERROR_GENERIC);

    /* Old handle invalid after reset; new handle valid */
    Handle oldH = handle_create(nodes, idx);
    (void)handle_node_inval_all(&nodes[idx]); /* bump again */
    FCL_ASSERT(!handle_valid(oldH, &nodes[idx]), FCL_ERROR_GENERIC);

    Handle newH = handle_create(nodes, idx);
    FCL_ASSERT(handle_valid(newH, &nodes[idx]), FCL_ERROR_GENERIC);
    printf("test_node_reset_generation passed.\n");
}

/* Demonstrate the wrap-around hazard if generation overflows to 0.
   With the current code (simple ++), setting gen to SIZE_MAX then bumping
   lands on 0 (invalid sentinel). A subsequently invalidated handle (gen=0)
   can compare equal and appear valid. This test *exposes* the issue. */
static void test_generation_wraparound_hazard_demo(void) {
    enum { N = 1 };
    HandleNode nodes[N]; init_nodes(nodes, N);
    size_t idx = 0;

    nodes[idx].generation = (size_t)-1; /* SIZE_MAX */
    Handle h = handle_create(nodes, idx); /* h.gen = SIZE_MAX */
    (void)handle_node_inval_all(&nodes[idx]); /* gen = 0 (wrap) */

    /* Now an invalidated handle (gen=0) would match node.gen=0. */
    handle_invalidate(&h);
    bool appears_valid = handle_valid(h, &nodes[idx]);
    FCL_ASSERT(appears_valid, FCL_ERROR_GENERIC); /* Demonstrates bug under wrap */

    printf("test_generation_wraparound_hazard_demo passed (exposes hazard).\n");
}

/* Demonstrate cross-array misuse risk (array identity not encoded). */
static void test_cross_array_misuse_demo(void) {
    enum { N = 2 };
    HandleNode A[N], B[N]; init_nodes(A, N); init_nodes(B, N);

    size_t idx = 1;
    Handle hA = handle_create(A, idx);

    /* Misuse: use handle from A on B — same generation, same index -> looks valid */
    uint64_t *pB = handle_node_get(B, hA);
    FCL_ASSERT(pB != NULL, FCL_ERROR_GENERIC); /* shows risk */
    printf("test_cross_array_misuse_demo passed (shows need for array identity).\n");
}

int main(void) {
    test_create_get_set_basic();
    test_handle_invalidate_only();
    test_node_invalidate_all_handles();
    test_node_reset_generation();
    test_generation_wraparound_hazard_demo(); /* exposes hazard until fixed */
    test_cross_array_misuse_demo();           /* exposes risk by design */
    printf("All FCL_handle tests finished.\n");
    return 0;
}
