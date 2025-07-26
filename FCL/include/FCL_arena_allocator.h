#pragma once
#include "FCL_bit.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "stddef.h"
#include "stdint.h"
#include "FCL_allocator.h"
#include "stdbool.h"

typedef struct FCL_ArenaAllocatorContext
{
    FCL_Allocator *parentAllocator;
    uint8_t *base;
    uint8_t *size;
    uint8_t *capacity;
} FCL_ArenaAllocatorContext;

FCL_Error FCL_arena_allocator_context_init(FCL_Allocator *allocator, size_t arenaCapacity, FCL_ArenaAllocatorContext *out)
{
    uint8_t *base = (uint8_t *)FCL_allocator_malloc(allocator, arenaCapacity);
    if (base == NULL) { return FCL_ERROR_ALLOC_FAILED; }

    *out = (FCL_ArenaAllocatorContext)
    {
        .parentAllocator = allocator,
        .base = base,
        .size = base,
        .capacity = (base + arenaCapacity),
    };
    return FCL_OK;
}

void *FCL_arena_allocator_malloc(FCL_ArenaAllocatorContext *ctx, size_t numBytes)
{
    numBytes = FCL_ROUND_UP(numBytes, sizeof(uint64_t));
    if ((ctx->size + numBytes) > ctx->capacity) { return NULL; }

    void *ret = ctx->base;
    ctx->size += numBytes;
    return ret;
}

void FCL_arena_allocator_free(FCL_ArenaAllocatorContext *ctx, void *ptr)
{
    FCL_ASSERT(false && "free operation is not supported for arena allocators", FCL_ERROR_NOT_SUPPORTED);
}

void FCL_arena_allocator_realloc(FCL_ArenaAllocatorContext *ctx, void *ptr)
{
    FCL_ASSERT(false && "realloc operation is not supported for arena allocators", FCL_ERROR_NOT_SUPPORTED);
}

FCL_Error FCL_arena_allocator_clear(FCL_ArenaAllocatorContext *ctx)
{
    ctx->size = ctx->base;
    return FCL_OK;
}

FCL_Error FCL_arena_allocator_destroy(FCL_ArenaAllocatorContext *ctx)
{
    FCL_allocator_free(ctx->parentAllocator, ctx->base);
    ctx->base = NULL;
    ctx->size = NULL;
    ctx->capacity = NULL;
    return FCL_OK;
}

#define FCL_ALLOCATOR_NAME          arena
#define FCL_ALLOCATOR_CONTEXT_TYPE  FCL_ArenaAllocatorContext
#define FCL_ALLOCATOR_MALLOC        FCL_arena_allocator_malloc
#define FCL_ALLOCATOR_FREE          FCL_arena_allocator_free
#define FCL_ALLOCATOR_REALLOC       FCL_arena_allocator_realloc
#define FCL_ALLOCATOR_CLEAR         FCL_arena_allocator_clear
#define FCL_ALLOCATOR_DESTROY       FCL_arena_allocator_destroy
#define FCL_ALLOCATOR_CUSTOM
#include "FCL_allocator.h"