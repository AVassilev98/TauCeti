#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stdbool.h"
#include "stddef.h"

/*
* FCL_dynamic_array.h requires the following definitions before inclusion
*   - FCL_DYNAMIC_ARRAY_TYPE
*/

#ifndef FCL_DYNAMIC_ARRAY_TYPE
#error  FCL_DYNAMIC_ARRAY_TYPE is not defined -- Required by [FCL_DynamicArray, FCL_DynamicArrayIterator]
#endif

#define FCL_DYNAMIC_ARRAY_TYPE int

#define FCL_DYNAMIC_ARRAY FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, DynamicArray)
typedef struct FCL_DYNAMIC_ARRAY
{
    FCL_DYNAMIC_ARRAY_TYPE *data;
    size_t size;
    size_t capacity;
} FCL_DYNAMIC_ARRAY;

#define FCL_DYNAMIC_ARRAY_ITERATOR FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, DynamicArrayIterator)
typedef struct FCL_DYNAMIC_ARRAY_ITERATOR
{
    FCL_DYNAMIC_ARRAY_TYPE *ptr;
} FCL_DYNAMIC_ARRAY_ITERATOR;


#define FCL_DYNAMIC_ARRAY_INIT FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_init)
FCL_Error FCL_DYNAMIC_ARRAY_INIT(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array, size_t initial_capacity);

#define FCL_DYNAMIC_ARRAY_DESTROY FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_destroy)
FCL_Error FCL_DYNAMIC_ARRAY_DESTROY(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array);

#define FCL_DYNAMIC_ARRAY_PUSH_BACK FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_push_back)
FCL_Error FCL_DYNAMIC_ARRAY_PUSH_BACK(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array, FCL_DYNAMIC_ARRAY_TYPE *p_type_arr, size_t count);

#define FCL_DYNAMIC_ARRAY_POP_BACK FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_pop_back)
FCL_Error FCL_DYNAMIC_ARRAY_POP_BACK(FCL_DYNAMIC_ARRAY *dynamic_array, FCL_DYNAMIC_ARRAY_TYPE *p_type_arr, size_t count);

#define FCL_DYNAMIC_ARRAY_GET FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_get)
FCL_DYNAMIC_ARRAY_TYPE *FCL_DYNAMIC_ARRAY_GET(FCL_DYNAMIC_ARRAY *dynamic_array, size_t index);

#define FCL_DYNAMIC_ARRAY_BEGIN FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_begin)
FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_BEGIN(FCL_DYNAMIC_ARRAY *dynamic_array);

#define FCL_DYNAMIC_ARRAY_END FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_end)
FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_END(FCL_DYNAMIC_ARRAY *dynamic_array);

#define FCL_DYNAMIC_ARRAY_ITERATOR_GET FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_iterator_get)
FCL_DYNAMIC_ARRAY_TYPE *FCL_DYNAMIC_ARRAY_ITERATOR_GET(FCL_DYNAMIC_ARRAY_ITERATOR iterator);

#define FCL_DYNAMIC_ARRAY_ITERATOR_NEXT FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_iterator_next)
FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_ITERATOR_NEXT(FCL_DYNAMIC_ARRAY_ITERATOR iterator);

#define FCL_DYNAMIC_ARRAY_ITERATOR_PREV FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_iterator_prev)
FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_ITERATOR_PREV(FCL_DYNAMIC_ARRAY_ITERATOR iterator);

#define FCL_DYNAMIC_ARRAY_ITERATOR_EQ FCL_NAME_GEN(FCL, FCL_DYNAMIC_ARRAY_TYPE, dynamic_array_iterator_eq)
bool FCL_DYNAMIC_ARRAY_ITERATOR_EQ(FCL_DYNAMIC_ARRAY_ITERATOR iterator, FCL_DYNAMIC_ARRAY_ITERATOR other);


FCL_Error FCL_DYNAMIC_ARRAY_INIT(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array, size_t initial_capacity)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(dynamic_array != NULL, FCL_ERROR_NULLPTR);

    FCL_DYNAMIC_ARRAY_TYPE *data = FCL_malloc(allocator, sizeof(FCL_DYNAMIC_ARRAY_TYPE) * initial_capacity);
    dynamic_array->data = data;
    dynamic_array->size = 0;
    dynamic_array->capacity = initial_capacity;

    return FCL_OK;
}

FCL_Error FCL_DYNAMIC_ARRAY_DESTROY(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(dynamic_array != NULL, FCL_ERROR_NULLPTR);

    FCL_free(allocator, dynamic_array->data);
    FCL_memset(dynamic_array, 0, sizeof(FCL_DYNAMIC_ARRAY));

    return FCL_OK;
}

FCL_Error FCL_DYNAMIC_ARRAY_PUSH_BACK(FCL_Allocator *allocator, FCL_DYNAMIC_ARRAY *dynamic_array, FCL_DYNAMIC_ARRAY_TYPE *p_type_arr, size_t count)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(dynamic_array != NULL, FCL_ERROR_NULLPTR);

    size_t new_capacity = dynamic_array->capacity;
    while (dynamic_array->size + count > new_capacity)
    {
        new_capacity <<= 1;
    }
    if (new_capacity > dynamic_array->capacity)
    {
        dynamic_array->data = (FCL_DYNAMIC_ARRAY_TYPE *)FCL_realloc(allocator, dynamic_array->data, new_capacity);
        FCL_ASSERT(dynamic_array->data, FCL_ERROR_NULLPTR);
        dynamic_array->capacity = new_capacity;
    }
    FCL_memcpy(dynamic_array->data + dynamic_array->size, p_type_arr, sizeof(FCL_DYNAMIC_ARRAY_TYPE) * count);
    dynamic_array->size += count;
    return FCL_OK;
}

FCL_Error FCL_DYNAMIC_ARRAY_POP_BACK(FCL_DYNAMIC_ARRAY *dynamic_array, FCL_DYNAMIC_ARRAY_TYPE *p_type_arr, size_t count)
{
    FCL_ASSERT(dynamic_array != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(p_type_arr != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(dynamic_array->size >= count, FCL_ERROR_INVALID_ARGUMENT);

    dynamic_array->size -= count;
    FCL_memcpy(p_type_arr, dynamic_array->data + dynamic_array->size, sizeof(FCL_DYNAMIC_ARRAY_TYPE) * count);
    return FCL_OK;
}

FCL_DYNAMIC_ARRAY_TYPE *FCL_DYNAMIC_ARRAY_GET(FCL_DYNAMIC_ARRAY *dynamic_array, size_t index)
{
    FCL_ASSERT(dynamic_array, FCL_ERROR_NULLPTR);
    FCL_ASSERT(index < dynamic_array->size, FCL_ERROR_NULLPTR);

    return dynamic_array->data + index;
}

FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_BEGIN(FCL_DYNAMIC_ARRAY *dynamic_array)
{
    FCL_ASSERT(dynamic_array, FCL_ERROR_NULLPTR);
    return (FCL_DYNAMIC_ARRAY_ITERATOR) { .ptr = dynamic_array->data };
}

FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_END(FCL_DYNAMIC_ARRAY *dynamic_array)
{
    FCL_ASSERT(dynamic_array, FCL_ERROR_NULLPTR);
    return (FCL_DYNAMIC_ARRAY_ITERATOR) { .ptr = dynamic_array->data + dynamic_array->size};
}

FCL_DYNAMIC_ARRAY_TYPE *FCL_DYNAMIC_ARRAY_ITERATOR_GET(FCL_DYNAMIC_ARRAY_ITERATOR iterator)
{
    return iterator.ptr;
}

FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_ITERATOR_NEXT(FCL_DYNAMIC_ARRAY_ITERATOR iterator)
{
    FCL_ASSERT(iterator.ptr, FCL_ERROR_NULLPTR);
    return (FCL_DYNAMIC_ARRAY_ITERATOR) { .ptr = iterator.ptr + 1ULL};
}

FCL_DYNAMIC_ARRAY_ITERATOR FCL_DYNAMIC_ARRAY_ITERATOR_PREV(FCL_DYNAMIC_ARRAY_ITERATOR iterator)
{
    FCL_ASSERT(iterator.ptr, FCL_ERROR_NULLPTR);
    return (FCL_DYNAMIC_ARRAY_ITERATOR) { .ptr = iterator.ptr - 1ULL};
}

bool FCL_DYNAMIC_ARRAY_ITERATOR_EQ(FCL_DYNAMIC_ARRAY_ITERATOR iterator, FCL_DYNAMIC_ARRAY_ITERATOR other)
{
    FCL_ASSERT(iterator.ptr, FCL_ERROR_NULLPTR);
    FCL_ASSERT(other.ptr, FCL_ERROR_NULLPTR);
    return (iterator.ptr == other.ptr);
}


#undef FCL_DYNAMIC_ARRAY_ITERATOR_GET
#undef FCL_DYNAMIC_ARRAY_ITERATOR_PREV
#undef FCL_DYNAMIC_ARRAY_ITERATOR_NEXT
#undef FCL_DYNAMIC_ARRAY_ITERATOR_EQ

#undef FCL_DYNAMIC_ARRAY_END
#undef FCL_DYNAMIC_ARRAY_BEGIN
#undef FCL_DYNAMIC_ARRAY_POP_BACK
#undef FCL_DYNAMIC_ARRAY_PUSH_BACK
#undef FCL_DYNAMIC_ARRAY_DESTROY
#undef FCL_DYNAMIC_ARRAY_INIT

#undef FCL_DYNAMIC_ARRAY_ITERATOR
#undef FCL_DYNAMIC_ARRAY