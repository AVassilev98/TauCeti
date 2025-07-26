#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"

#ifndef FCL_POOL_ALLOCATOR_TYPE
#error FCL_POOL_ALLOCATOR_TYPE type is not defined -- Required for defining pool allocator
#endif

#define FCL_RING_BUFFER_TYPE size_t
#include "FCL_ring_buffer.h"

#define FCL_POOL_ALLOCATOR_CONTEXT FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, PoolAllocatorContext)
typedef struct FCL_POOL_ALLOCATOR_CONTEXT
{
    FCL_Allocator *baseAllocator;
    FCL_size_t_RingBuffer freeList;
    FCL_POOL_ALLOCATOR_TYPE elementPool[];
} FCL_POOL_ALLOCATOR_CONTEXT;

#define FCL_POOL_ALLOCATOR FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, PoolAllocator)
typedef struct FCL_POOL_ALLOCATOR
{
    FCL_POOL_ALLOCATOR_CONTEXT *FCL_PoolAllocatorContext;
    FCL_POOL_ALLOCATOR_TYPE *(*FCL_allocator_malloc)(FCL_POOL_ALLOCATOR_CONTEXT *context);
    FCL_Error (*FCL_allocator_free)(FCL_POOL_ALLOCATOR_CONTEXT *context, FCL_POOL_ALLOCATOR_TYPE *ptr);
    FCL_Error (*FCL_allocator_clear)(FCL_POOL_ALLOCATOR_CONTEXT *context);
    FCL_Error (*FCL_allocator_destroy)(FCL_POOL_ALLOCATOR_CONTEXT *context);
} FCL_POOL_ALLOCATOR;

#define FCL_POOL_ALLOCATOR_MALLOC FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, pool_allocator_malloc)
FCL_POOL_ALLOCATOR_TYPE *FCL_POOL_ALLOCATOR_MALLOC(FCL_POOL_ALLOCATOR_CONTEXT *context)
{
    FCL_Error status = FCL_OK;
    size_t index = SIZE_MAX;

    if (context->freeList.size == 0) { return NULL; }

    status = FCL_size_t_ring_buffer_pop(&context->freeList, &index);
    if (status != FCL_OK) { return NULL; }
    
    return &context->elementPool[index];
}

#define FCL_POOL_ALLOCATOR_FREE FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, pool_allocator_free)
FCL_Error FCL_POOL_ALLOCATOR_FREE(FCL_POOL_ALLOCATOR_CONTEXT *context, FCL_POOL_ALLOCATOR_TYPE *ptr)
{
    FCL_Error status = FCL_OK;
    FCL_ASSERT((ptr - context->elementPool) % sizeof(FCL_POOL_ALLOCATOR_TYPE) == 0, FCL_ERROR_INVALID_ARGUMENT);
    size_t index = (ptr - context->elementPool) / sizeof(FCL_POOL_ALLOCATOR_TYPE);

    status = FCL_size_t_ring_buffer_push(&context->freeList, &index);
    return status;
}

#define FCL_POOL_ALLOCATOR_DESTROY FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, pool_allocator_destroy)
FCL_Error FCL_POOL_ALLOCATOR_DESTROY(FCL_POOL_ALLOCATOR_CONTEXT *context)
{
    FCL_Error status = FCL_size_t_ring_buffer_destroy(context->baseAllocator, &context->freeList);
    context->baseAllocator->FCL_allocator_free(context->baseAllocator, context->elementPool);

    context->baseAllocator = NULL;
    return status;
}

#define FCL_POOL_ALLOCATOR_CLEAR FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, pool_allocator_clear)
FCL_Error FCL_POOL_ALLOCATOR_CLEAR(FCL_POOL_ALLOCATOR_CONTEXT *context)
{
    FCL_Error status = FCL_OK;
    size_t index = SIZE_MAX;
    while (context->freeList.size > 0)
    {
        status = FCL_size_t_ring_buffer_pop(&context->freeList, &index);
        if (status != FCL_OK) { goto cleanup; }
    }

    while (context->freeList.size < context->freeList.capacity)
    {
        status = FCL_size_t_ring_buffer_push(&context->freeList, &context->freeList.size);
    }
    FCL_memset(context->elementPool, 0ULL, sizeof(FCL_POOL_ALLOCATOR_TYPE) * context->freeList.capacity);

    cleanup:
    if (status != FCL_OK)
    {
        return FCL_POOL_ALLOCATOR_DESTROY(context);
    }
    return FCL_OK;
}


#define FCL_POOL_ALLOCATOR_INIT FCL_NAME_GEN(FCL, FCL_POOL_ALLOCATOR_TYPE, pool_allocator_init)
void FCL_POOL_ALLOCATOR_INIT(FCL_Allocator *baseAllocator, FCL_POOL_ALLOCATOR *poolAllocatorOut, size_t numBits)
{
    FCL_Error status = FCL_OK;
    poolAllocatorOut = NULL;
    const size_t elementPoolElemCount = (1ULL << numBits);
    const size_t elementPoolSize = elementPoolElemCount * sizeof(FCL_POOL_ALLOCATOR_TYPE);

    FCL_POOL_ALLOCATOR_CONTEXT *ctx = (FCL_POOL_ALLOCATOR_CONTEXT *)baseAllocator->FCL_allocator_malloc(baseAllocator->context, 
                                    sizeof(FCL_POOL_ALLOCATOR_CONTEXT) + elementPoolSize);
    if (ctx == NULL) { goto cleanup; }

    status = FCL_size_t_ring_buffer_init(baseAllocator, &ctx->freeList, numBits);
    if (status != FCL_OK) { goto cleanup; }
    
    FCL_memset(ctx->elementPool, 0ULL, elementPoolSize);
    
    cleanup:
    if (status != FCL_OK)
    {
        if (ctx != NULL)
        {
            baseAllocator->FCL_allocator_free(ctx);
        }
        poolAllocatorOut = NULL;
    }
    else
    {
        *poolAllocatorOut = (FCL_POOL_ALLOCATOR) {
            .FCL_PoolAllocatorContext = ctx,
            .FCL_allocator_malloc = FCL_POOL_ALLOCATOR_MALLOC,
            .FCL_allocator_free = FCL_POOL_ALLOCATOR_FREE,
            .FCL_allocator_clear = FCL_POOL_ALLOCATOR_CLEAR,
            .FCL_allocator_destroy = FCL_POOL_ALLOCATOR_DESTROY
        };
    }
}
#undef FCL_POOL_ALLOCATOR_INIT

#undef FCL_POOL_ALLOCATOR_MALLOC
#undef FCL_POOL_ALLOCATOR_FREE
#undef FCL_POOL_ALLOCATOR_CLEAR
#undef FCL_POOL_ALLOCATOR_DESTROY

#undef FCL_POOL_ALLOCATOR
#undef FCL_POOL_ALLOCATOR_CONTEXT
#undef FCL_POOL_ALLOCATOR_TYPE
#undef FCL_RING_BUFFER_TYPE
