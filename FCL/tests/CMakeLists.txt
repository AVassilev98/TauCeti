function(CreateFCLTest TestName TargetName Sources)
    add_executable(${TargetName} ${Sources})
    target_compile_options(${TargetName} PRIVATE -g)
    add_test(NAME ${TestName} 
        COMMAND ${TargetName}
    )
endfunction()

CreateFCLTest(SpanTests test_span test_span.c)
CreateFCLTest(SinglyLinkedListTests test_slist test_slist.c)
CreateFCLTest(DoublyLinkedListTests test_dlist test_dlist.c)
CreateFCLTest(DynamicArrayTests test_dynamic_array test_dynamic_array.c)
CreateFCLTest(RingBufferTests test_ring_buffer test_ring_buffer.c)
CreateFCLTest(StringTests test_string test_string.c)
CreateFCLTest(HashMapTests test_hashmap test_hashmap.c)
CreateFCLTest(HashSetTests test_hashset test_hashset.c)
CreateFCLTest(TestBitvector test_bitvector test_bitvector.c)
CreateFCLTest(TestLRU test_LRU test_LRU.c)
CreateFCLTest(TestLRUStress test_LRU_stress test_LRU_stress.c)
CreateFCLTest(TestHandle test_handle test_handle.c)
CreateFCLTest(TestArenaAllocator test_arena_allocator test_arena_allocator.c)
CreateFCLTest(TestBitUtils test_bit test_bit.c)

add_custom_target(FCLRunTests 
    COMMAND ctest --output-on-failure
    DEPENDS test_span
    DEPENDS test_slist
    DEPENDS test_dlist
    DEPENDS test_dynamic_array
    DEPENDS test_string
    DEPENDS test_hashmap
    DEPENDS test_hashset
    DEPENDS test_bitvector
    DEPENDS test_LRU
    DEPENDS test_LRU_stress
    DEPENDS test_handle
    DEPENDS test_arena_allocator
    DEPENDS test_bit
)