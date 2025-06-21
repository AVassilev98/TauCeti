function(CreateFCLTest TestName TargetName Sources)
    add_executable(${TargetName} ${Sources})
    target_compile_options(${TargetName} PRIVATE -g)
    add_test(NAME ${TestName} 
        COMMAND ${TargetName}
    )
endfunction()

CreateFCLTest(SpanTests test_span test_span.c)
CreateFCLTest(ListTests test_list test_list.c)
CreateFCLTest(DynamicArrayTests test_dynamic_array test_dynamic_array.c)
CreateFCLTest(RingBufferTests test_ring_buffer test_ring_buffer.c)
CreateFCLTest(StringTests test_string test_string.c)

add_custom_target(FCLRunTests 
    COMMAND ctest --output-on-failure
    DEPENDS test_span
    DEPENDS test_list
    DEPENDS test_dynamic_array
    DEPENDS test_string
)