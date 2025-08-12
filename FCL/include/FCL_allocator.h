#include "FCL_error.h"
#include "FCL_macros.h"
#include "stddef.h"

#ifndef FCL_ALLOCATOR_H
#define FCL_ALLOCATOR_H

typedef struct FCL_Allocator
{
    void *context;
    void *(*FCL_allocator_malloc)(void *context, size_t size);
    void  (*FCL_allocator_free)(void *context, void *ptr);
    void *(*FCL_allocator_realloc)(void *context, void *ptr, size_t newSize);
    FCL_Error (*FCL_allocator_clear)(void *context);
    FCL_Error (*FCL_allocator_destroy)(void *context);
} FCL_Allocator;

static inline void *FCL_allocator_malloc(FCL_Allocator *alloc, size_t size) { return alloc->FCL_allocator_malloc(alloc->context, size); }
static inline void  FCL_allocator_free(FCL_Allocator *alloc, void *ptr) { return alloc->FCL_allocator_free(alloc->context, ptr); }
static inline void *FCL_allocator_realloc(FCL_Allocator *alloc, void *ptr, size_t newSize) { return alloc->FCL_allocator_realloc(alloc->context, ptr, newSize); }
static inline FCL_Error FCL_allocator_clear(FCL_Allocator *alloc) { return alloc->FCL_allocator_clear(alloc->context); }
static inline FCL_Error FCL_allocator_destroy(FCL_Allocator *alloc) { return alloc->FCL_allocator_destroy(alloc->context); }

#endif // FCL_ALLOCATOR_H

#ifdef FCL_ALLOCATOR_CUSTOM
#ifndef FCL_ALLOCATOR_NAME
#error FCL_ALLOCATOR_NAME name is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_CONTEXT_TYPE
#error FCL_ALLOCATOR_CONTEXT_TYPE struct is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_MALLOC
#error void *FCL_ALLOCATOR_MALLOC(size_t) function is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_FREE
#error void FCL_ALLOCATOR_FREE(void *) function is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_REALLOC
#error void *FCL_ALLOCATOR_REALLOC(void *, size_t) function is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_CLEAR
#define FCL_ALLOCATOR_CLEAR FCL_allocator_clear_stub
    FCL_Error FCL_allocator_clear_stub(void *ctx) { return FCL_OK; }
#endif
#ifndef FCL_ALLOCATOR_DESTROY
#define FCL_ALLOCATOR_DESTROY FCL_allocator_destroy_stub
    FCL_Error FCL_allocator_destroy_stub(void *ctx) { return FCL_OK; }
#endif


#define FCL_ALLOCATOR_BIND FCL_NAME_GEN(FCL, FCL_ALLOCATOR_NAME, allocator_bind)
void FCL_ALLOCATOR_BIND(FCL_ALLOCATOR_CONTEXT_TYPE *context, FCL_Allocator *out)
{
    FCL_ASSERT(context != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(out != NULL, FCL_ERROR_NULLPTR);
    *out = (FCL_Allocator)
    {
        .context = context,
        .FCL_allocator_malloc = (void *(*)(void *, size_t))FCL_ALLOCATOR_MALLOC,
        .FCL_allocator_free = (void (*)(void *, void *))FCL_ALLOCATOR_FREE,
        .FCL_allocator_realloc = (void *(*)(void *, void *, unsigned long))FCL_ALLOCATOR_REALLOC,
        .FCL_allocator_clear = (FCL_Error (*)(void *))FCL_ALLOCATOR_CLEAR,
        .FCL_allocator_destroy = (FCL_Error (*)(void *))FCL_ALLOCATOR_DESTROY,
    };
}
#undef FCL_ALLOCATOR_BIND


#undef FCL_ALLOCATOR_REALLOC
#undef FCL_ALLOCATOR_FREE
#undef FCL_ALLOCATOR_MALLOC
#undef FCL_ALLOCATOR_CONTEXT_TYPE
#undef FCL_ALLOCATOR_NAME
#undef FCL_ALLOCATOR_CLEAR
#undef FCL_ALLOCATOR_DESTROY
#undef FCL_ALLOCATOR_CUSTOM
#endif