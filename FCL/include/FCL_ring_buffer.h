#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "limits.h"

/*
* FCL_ring_buffer.h requires the following definitions before inclusion
*   - FCL_RING_BUFFER_TYPE
*/

#ifndef FCL_RING_BUFFER_TYPE
#error  FCL_RING_BUFFER_TYPE is not defined -- Required by [FCL_RingBuffer]
#endif

#define FCL_RING_BUFFER FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, RingBuffer)
typedef struct FCL_RING_BUFFER
{
    FCL_RING_BUFFER_TYPE *data;
    size_t size;
    size_t capacity;
    size_t head;
    size_t tail;
} FCL_RING_BUFFER;

#define FCL_RING_BUFFER_INIT FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, ring_buffer_init)
FCL_Error FCL_RING_BUFFER_INIT(FCL_Allocator *allocator, FCL_RING_BUFFER *ring_buffer, size_t num_bits);

#define FCL_RING_BUFFER_DESTROY FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, ring_buffer_destroy)
FCL_Error FCL_RING_BUFFER_DESTROY(FCL_Allocator *allocator, FCL_RING_BUFFER *ring_buffer);

#define FCL_RING_BUFFER_PUSH FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, ring_buffer_push)
FCL_Error FCL_RING_BUFFER_PUSH(FCL_RING_BUFFER *ring_buffer, FCL_RING_BUFFER_TYPE *elem);

#define FCL_RING_BUFFER_POP FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, ring_buffer_pop)
FCL_Error FCL_RING_BUFFER_POP(FCL_RING_BUFFER *ring_buffer, FCL_RING_BUFFER_TYPE *out);

#define FCL_RING_BUFFER_GET FCL_NAME_GEN(FCL, FCL_RING_BUFFER_TYPE, ring_buffer_get)
FCL_RING_BUFFER_TYPE *FCL_RING_BUFFER_GET(FCL_RING_BUFFER *ring_buffer, size_t index);

FCL_Error FCL_RING_BUFFER_INIT(FCL_Allocator *allocator, FCL_RING_BUFFER *ring_buffer, size_t num_bits)
{
    FCL_ASSERT(allocator, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ring_buffer, FCL_ERROR_NULLPTR);
    FCL_ASSERT(num_bits > 1 && num_bits <= (sizeof(size_t) * CHAR_BIT), FCL_ERROR_INVALID_ARGUMENT);

    size_t buffer_count = 1ULL << (num_bits - 1);
    FCL_RING_BUFFER_TYPE *data = FCL_allocator_malloc(allocator, sizeof(FCL_RING_BUFFER_TYPE) * buffer_count);
    if (!data)
    {
        return FCL_ERROR_ALLOC_FAILED;
    }

    ring_buffer->data = data;
    ring_buffer->size = 0ULL;
    ring_buffer->capacity = buffer_count;
    ring_buffer->head = 0ULL;
    ring_buffer->tail = 0ULL;

    return FCL_OK;
}

FCL_Error FCL_RING_BUFFER_DESTROY(FCL_Allocator *allocator, FCL_RING_BUFFER *ring_buffer)
{
    FCL_ASSERT(allocator, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ring_buffer, FCL_ERROR_NULLPTR);

    FCL_allocator_free(allocator, ring_buffer->data);
    FCL_memset(ring_buffer, 0, sizeof(FCL_RING_BUFFER));

    return FCL_OK;
}

FCL_Error FCL_RING_BUFFER_PUSH(FCL_RING_BUFFER *ring_buffer, FCL_RING_BUFFER_TYPE *const elem)
{
    FCL_ASSERT(ring_buffer != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(elem != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ring_buffer->size != ring_buffer->capacity, FCL_ERROR_INVALID_OPERATION);

    FCL_memcpy(ring_buffer->data + ring_buffer->tail, elem, sizeof(FCL_RING_BUFFER_TYPE));
    ring_buffer->tail = (ring_buffer->tail + 1ULL) & (ring_buffer->capacity - 1ULL);
    ring_buffer->size++;
    return FCL_OK;
}

FCL_Error FCL_RING_BUFFER_POP(FCL_RING_BUFFER *ring_buffer, FCL_RING_BUFFER_TYPE *out)
{
    FCL_ASSERT(ring_buffer != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(out != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(ring_buffer->size, FCL_ERROR_INVALID_OPERATION);

    FCL_memcpy(out, ring_buffer->data + ring_buffer->head, sizeof(FCL_RING_BUFFER_TYPE));
    ring_buffer->size--;
    ring_buffer->head = (ring_buffer->head + 1ULL) & (ring_buffer->capacity - 1ULL);
    return FCL_OK;
}

FCL_RING_BUFFER_TYPE *FCL_RING_BUFFER_GET(FCL_RING_BUFFER *ring_buffer, size_t index)
{
    FCL_ASSERT(ring_buffer != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(index < ring_buffer->size, FCL_ERROR_INVALID_ARGUMENT);

    size_t real_index = (ring_buffer->head + index) & (ring_buffer->capacity - 1ULL);
    return ring_buffer->data + real_index;
}


#undef FCL_RING_BUFFER_INIT
#undef FCL_RING_BUFFER_DESTROY
#undef FCL_RING_BUFFER_PUSH
#undef FCL_RING_BUFFER_POP
#undef FCL_RING_BUFFER_GET

#undef FCL_RING_BUFFER
#undef FCL_RING_BUFFER_TYPE