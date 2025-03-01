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
} FCL_Allocator;

#endif // FCL_ALLOCATOR_H

#ifdef FCL_ALLOCATOR_CUSTOM
#ifndef FCL_ALLOCATOR_TYPE
#error FCL_ALLOCATOR_TYPE type is not defined -- Required for defining custom allocator
#endif
#ifndef FCL_ALLOCATOR_CONTEXT
#error FCL_ALLOCATOR_CONTEXT struct is not defined -- Required for defining custom allocator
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

#define FCL_ALLOCATOR_INIT FCL_NAME_GEN(FCL, FCL_ALLOCATOR_TYPE, allocator_init)
void FCL_ALLOCATOR_INIT(FCL_ALLOCATOR_CONTEXT *context, FCL_Allocator *out)
{
    FCL_ASSERT(context != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(out != NULL, FCL_ERROR_NULLPTR);
    *out = (FCL_Allocator)
    {
        .context = context,
        .FCL_allocator_malloc = FCL_ALLOCATOR_MALLOC,
        .FCL_allocator_free = FCL_ALLOCATOR_FREE,
        .FCL_allocator_realloc = FCL_ALLOCATOR_REALLOC,
    };
}
#undef FCL_ALLOCATOR_INIT


#undef FCL_ALLOCATOR_REALLOC
#undef FCL_ALLOCATOR_FREE
#undef FCL_ALLOCATOR_MALLOC
#undef FCL_ALLOCATOR_CONTEXT
#undef FCL_ALLOCATOR_TYPE
#undef FCL_ALLOCATOR_CUSTOM
#endif