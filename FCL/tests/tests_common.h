#pragma once

#include "stdio.h"
#include "stdlib.h"

#define FCL_USER_DEFINED_ASSERT(cond, err_code)                                 \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "%s:%d - %s: Assertion failed: %s with code %s\n",  \
                __FILE__, __LINE__, __func__, #cond, #err_code);                \
            abort();                                                            \
        }                                                                       \
    } while (0)
#include "FCL_error.h"


#include "FCL_allocator.h"
void *generic_malloc(void *context, size_t size) { return malloc(size); }
void  generic_free(void *context, void *ptr) { free(ptr); }
void *generic_realloc(void *context, void *ptr, size_t new_size) { return realloc(ptr, new_size); }

FCL_Allocator g_genericAllocator = {
    .context = NULL,
    .FCL_allocator_malloc = generic_malloc,
    .FCL_allocator_free = generic_free,
    .FCL_allocator_realloc = generic_realloc,
};
