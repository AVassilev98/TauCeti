add_executable(test_span test_span.c)
add_test(NAME SpanTests 
    COMMAND test_span
)

add_executable(test_list test_list.c)
add_test(NAME ListTests 
    COMMAND test_list
)

add_executable(test_dynamic_array test_dynamic_array.c)
add_test(NAME DynamicArrayTests 
    COMMAND test_dynamic_array
)

add_executable(test_ring_buffer test_ring_buffer.c)
add_test(NAME RingBufferTests 
    COMMAND test_ring_buffer
)

add_custom_target(FCLRunTests 
    COMMAND ctest --output-on-failure
    DEPENDS test_span
    DEPENDS test_list
    DEPENDS test_dynamic_array
    DEPENDS test_ring_buffer
)