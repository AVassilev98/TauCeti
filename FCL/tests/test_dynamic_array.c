#include "tests_common.h"

#include "FCL_allocator.h"
#include "FCL_memory.h"
#include <stdio.h>

#define FCL_DYNAMIC_ARRAY_TYPE int
#include "FCL_dynamic_array.h"

void test_dynamic_array_initialization() {
    FCL_int_DynamicArray array;
    FCL_ASSERT(FCL_int_dynamic_array_init(&g_genericAllocator, &array, 10) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(array.size == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(array.capacity == 10, FCL_ERROR_GENERIC);
    printf("test_dynamic_array_initialization passed.\n");
}

void test_dynamic_array_push_back() {
    FCL_int_DynamicArray array;
    FCL_int_dynamic_array_init(&g_genericAllocator, &array, 2);

    int values[] = {1, 2, 3};
    FCL_ASSERT(FCL_int_dynamic_array_push_back(&g_genericAllocator, &array, values, 3) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(array.size == 3, FCL_ERROR_GENERIC);
    FCL_ASSERT(array.capacity >= 3, FCL_ERROR_GENERIC);
    printf("test_dynamic_array_push_back passed.\n");
}

void test_dynamic_array_pop_back() {
    FCL_int_DynamicArray array;
    FCL_int_dynamic_array_init(&g_genericAllocator, &array, 3);
    
    int values[] = {1, 2, 3};
    FCL_int_dynamic_array_push_back(&g_genericAllocator,&array, values, 3);
    int popped[2];
    FCL_ASSERT(FCL_int_dynamic_array_pop_back(&array, popped, 2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(array.size == 1, FCL_ERROR_GENERIC);
    printf("test_dynamic_array_pop_back passed.\n");
}

void test_dynamic_array_get() {
    FCL_int_DynamicArray array;
    FCL_int_dynamic_array_init(&g_genericAllocator, &array, 5);
    
    int values[] = {10, 20, 30};
    FCL_int_dynamic_array_push_back(&g_genericAllocator, &array, values, 3);
    FCL_ASSERT(*FCL_int_dynamic_array_get(&array, 1) == 20, FCL_ERROR_GENERIC);
    printf("test_dynamic_array_get passed.\n");
}

void test_dynamic_array_iteration() {
    FCL_int_DynamicArray array;
    FCL_int_dynamic_array_init(&g_genericAllocator, &array, 3);
    
    int values[] = {100, 200, 300};
    FCL_int_dynamic_array_push_back(&g_genericAllocator, &array, values, 3);
    
    FCL_int_DynamicArrayIterator it = FCL_int_dynamic_array_begin(&array);
    FCL_ASSERT(*it.ptr == 100, FCL_ERROR_GENERIC);
    it = FCL_int_dynamic_array_iterator_next(it);
    FCL_ASSERT(*it.ptr == 200, FCL_ERROR_GENERIC);
    it = FCL_int_dynamic_array_iterator_next(it);
    FCL_ASSERT(*it.ptr == 300, FCL_ERROR_GENERIC);
    printf("test_dynamic_array_iteration passed.\n");
}

int main() {
    test_dynamic_array_initialization();
    test_dynamic_array_push_back();
    test_dynamic_array_pop_back();
    test_dynamic_array_get();
    test_dynamic_array_iteration();
    printf("All tests passed!\n");
    return 0;
}