#include "tests_common.h"

#include <assert.h>
#include "FCL_allocator.h"
#include <stdio.h>

#define FCL_RING_BUFFER_TYPE int
#include "FCL_ring_buffer.h"

void test_ring_buffer()
{

    FCL_int_RingBuffer ring_buffer;
    size_t buffer_size_bits = 4; // 2^(4-1) = 8 elements

    // Test Initialization
    assert(FCL_int_ring_buffer_init(&g_genericAllocator, &ring_buffer, buffer_size_bits) == FCL_OK);
    assert(ring_buffer.capacity == 8);
    assert(ring_buffer.size == 0);

    // Test Push
    int val = 10;
    assert(FCL_int_ring_buffer_push(&ring_buffer, &val) == FCL_OK);
    assert(ring_buffer.size == 1);

    // Test Get
    int *retrieved = FCL_int_ring_buffer_get(&ring_buffer, 0);
    assert(retrieved != NULL && *retrieved == 10);

    // Test Pop
    int out;
    assert(FCL_int_ring_buffer_pop(&ring_buffer, &out) == FCL_OK);
    assert(out == 10);
    assert(ring_buffer.size == 0);

    // Fill the buffer to capacity
    for (int i = 0; i < ring_buffer.capacity; i++)
    {
        val = i;
        assert(FCL_int_ring_buffer_push(&ring_buffer, &val) == FCL_OK);
    }
    assert(ring_buffer.size == ring_buffer.capacity);

    // Test Sequential Pop
    for (int i = 0; i < ring_buffer.capacity; i++)
    {
        assert(FCL_int_ring_buffer_pop(&ring_buffer, &out) == FCL_OK);
        assert(out == i);
    }
    assert(ring_buffer.size == 0);

    // Test Destruction
    assert(FCL_int_ring_buffer_destroy(&g_genericAllocator, &ring_buffer) == FCL_OK);
    printf("All ring buffer tests passed!\n");
}

int main()
{
    test_ring_buffer();
    return 0;
}
