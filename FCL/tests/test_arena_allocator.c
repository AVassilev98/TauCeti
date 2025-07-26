#include "tests_common.h"
#include "FCL_arena_allocator.h"
#include "FCL_bit.h"
#include "FCL_memory.h"
#include <stdint.h>
#include <stdio.h>

#define ARENA_CAPACITY 1024

static void test_arena_init() {
    FCL_ArenaAllocatorContext ctx;
    FCL_ASSERT(FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(ctx.base != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(ctx.capacity == ctx.base + ARENA_CAPACITY, FCL_ERROR_GENERIC);
    printf("test_arena_init passed.\n");
}

static void test_arena_malloc_basic() {
    FCL_ArenaAllocatorContext ctx;
    FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx);

    void *ptr = FCL_arena_allocator_malloc(&ctx, 32);
    FCL_ASSERT(ptr != NULL, FCL_ERROR_GENERIC);
    printf("test_arena_malloc_basic passed.\n");
}

static void test_arena_malloc_alignment() {
    FCL_ArenaAllocatorContext ctx;
    FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx);

    for (int i = 0; i < 5; ++i) {
        void *ptr = FCL_arena_allocator_malloc(&ctx, i + 1);  // alloc 1..5 bytes
        FCL_ASSERT(((uintptr_t)ptr % 8) == 0, FCL_ERROR_GENERIC);
    }

    printf("test_arena_malloc_alignment passed.\n");
}

static void test_arena_malloc_overflow() {
    FCL_ArenaAllocatorContext ctx;
    FCL_arena_allocator_context_init(&g_genericAllocator, 64, &ctx);

    void *a = FCL_arena_allocator_malloc(&ctx, 48);
    FCL_ASSERT(a != NULL, FCL_ERROR_GENERIC);
    void *b = FCL_arena_allocator_malloc(&ctx, 32);  // exceeds remaining space
    FCL_ASSERT(b == NULL, FCL_ERROR_GENERIC);

    printf("test_arena_malloc_overflow passed.\n");
}

static void test_arena_clear_and_reuse() {
    FCL_ArenaAllocatorContext ctx;
    FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx);

    void *a = FCL_arena_allocator_malloc(&ctx, 64);
    FCL_arena_allocator_clear(&ctx);
    void *b = FCL_arena_allocator_malloc(&ctx, 64);
    FCL_ASSERT(a == b, FCL_ERROR_GENERIC);  // memory reused

    printf("test_arena_clear_and_reuse passed.\n");
}

static void test_arena_destroy() {
    FCL_ArenaAllocatorContext ctx;
    FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx);
    FCL_arena_allocator_destroy(&ctx);

    FCL_ASSERT(ctx.base == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(ctx.size == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(ctx.capacity == NULL, FCL_ERROR_GENERIC);
    printf("test_arena_destroy passed.\n");
}

static void test_arena_allocator_bind() {
    FCL_ArenaAllocatorContext ctx;
    FCL_Allocator bound;

    FCL_arena_allocator_context_init(&g_genericAllocator, ARENA_CAPACITY, &ctx);
    FCL_arena_allocator_bind(&ctx, &bound);  // This uses your defined macro

    // Allocate 64 bytes using the bound allocator interface
    void *ptr = FCL_allocator_malloc(&bound, 64);
    FCL_ASSERT(ptr != NULL, FCL_ERROR_GENERIC);

    // Check that allocator operations correctly affect arena context
    FCL_ASSERT((uint8_t *)ptr >= ctx.base - 64 && (uint8_t *)ptr < ctx.capacity, FCL_ERROR_GENERIC);

    // Clear and test reuse
    FCL_allocator_clear(&bound);
    void *ptr2 = FCL_allocator_malloc(&bound, 64);
    FCL_ASSERT(ptr2 == ctx.base, FCL_ERROR_GENERIC);

    FCL_allocator_destroy(&bound);
    printf("test_arena_allocator_bind passed.\n");
}

int main(void) {
    test_arena_init();
    test_arena_malloc_basic();
    test_arena_malloc_alignment();
    test_arena_malloc_overflow();
    test_arena_clear_and_reuse();
    test_arena_destroy();
    test_arena_allocator_bind();

    printf("All Arena Allocator tests passed.\n");
    return 0;
}
