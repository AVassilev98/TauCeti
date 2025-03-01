#include "FCL_error.h"
#include "FCL_macros.h"
#include "stddef.h"
#include "stdbool.h"

/*
* FCL_span.h requires the following definitions before inclusion
*   - FCL_SPAN_TYPE
*/

#ifndef FCL_SPAN_TYPE
#error  FCL_SPAN_TYPE is not defined -- Required by [FCL_Span, FCL_SpanIterator]
#endif


#define FCL_SPAN FCL_NAME_GEN(FCL, FCL_SPAN_TYPE, Span)
typedef struct FCL_SPAN
{
    FCL_SPAN_TYPE *data;
    size_t count;
} FCL_SPAN;

#define FCL_SPAN_ITERATOR FCL_NAME_GEN(FCL, FCL_SPAN_TYPE, SpanIterator)
typedef struct FCL_SPAN_ITERATOR
{
    FCL_SPAN_TYPE *ptr;
} FCL_SPAN_ITERATOR;

#define FCL_SPAN_MAKE FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_make)
static inline FCL_SPAN FCL_SPAN_MAKE(FCL_SPAN_TYPE *ptr, size_t count)
{
    FCL_ASSERT(ptr != NULL, FCL_ERROR_NULLPTR);
    return (FCL_SPAN){
        .data = ptr,
        .count = count
    };
}
#undef FCL_SPAN_MAKE

#define FCL_SPAN_GET FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_get)
static inline FCL_SPAN_TYPE *FCL_SPAN_GET(FCL_SPAN span, size_t index);

#define FCL_SPAN_BEGIN FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_begin)
static inline FCL_SPAN_ITERATOR FCL_SPAN_BEGIN(FCL_SPAN span);

#define FCL_SPAN_END FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_end)
static inline FCL_SPAN_ITERATOR FCL_SPAN_END(FCL_SPAN span);

#define FCL_SPAN_ITERATOR_MAKE FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_iterator_make)
static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_MAKE(FCL_SPAN span, size_t index);

#define FCL_SPAN_ITERATOR_NEXT FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_iterator_next)
static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_NEXT(FCL_SPAN_ITERATOR iterator);

#define FCL_SPAN_ITERATOR_PREV FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_iterator_prev)
static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_PREV(FCL_SPAN_ITERATOR iterator);

#define FCL_SPAN_ITERATOR_EQ FCL_NAME_GEN(fcl, FCL_SPAN_TYPE, span_iterator_eq)
static inline bool FCL_SPAN_ITERATOR_EQ(FCL_SPAN_ITERATOR iterator, FCL_SPAN_ITERATOR other);

static inline FCL_SPAN_TYPE *FCL_SPAN_GET(FCL_SPAN span, size_t index)
{
    FCL_ASSERT(index < span.count, FCL_ERROR_OUT_OF_BOUNDS);
    return (FCL_SPAN_TYPE *)(span.data + index);
}

static inline FCL_SPAN_ITERATOR FCL_SPAN_BEGIN(FCL_SPAN span)
{
    return (FCL_SPAN_ITERATOR){ span.data };
}

static inline FCL_SPAN_ITERATOR FCL_SPAN_END(FCL_SPAN span)
{
    return (FCL_SPAN_ITERATOR){ span.data + span.count};
}

static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_MAKE(FCL_SPAN span, size_t index)
{
    return (FCL_SPAN_ITERATOR){ span.data + index};
}

static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_NEXT(FCL_SPAN_ITERATOR iterator)
{
    return (FCL_SPAN_ITERATOR){ iterator.ptr + 1ULL};
}

static inline FCL_SPAN_ITERATOR FCL_SPAN_ITERATOR_PREV(FCL_SPAN_ITERATOR iterator)
{
    return (FCL_SPAN_ITERATOR){ iterator.ptr - 1ULL};
}

static inline bool FCL_SPAN_ITERATOR_EQ(FCL_SPAN_ITERATOR iterator, FCL_SPAN_ITERATOR other)
{
    return iterator.ptr == other.ptr;
}


#undef FCL_SPAN_GET
#undef FCL_SPAN_BEGIN
#undef FCL_SPAN_END

#undef FCL_SPAN_ITERATOR_MAKE
#undef FCL_SPAN_ITERATOR_NEXT
#undef FCL_SPAN_ITERATOR_PREV
#undef FCL_SPAN_ITERATOR_EQ

#undef FCL_SPAN
#undef FCL_SPAN_ITERATOR
#undef FCL_SPAN_TYPE
