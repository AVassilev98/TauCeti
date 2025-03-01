#include "tests_common.h"
#include "FCL_macros.h"
#include "FCL_allocator.h"
#include <stdio.h>

#define FCL_LIST_TYPE int
#include "FCL_list.h"

void test_list_initialization() {
    FCL_int_List list;
    FCL_ASSERT(FCL_int_list_init(&list) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_list_initialization passed.\n");
}

void test_list_append() {
    FCL_int_List list;
    FCL_int_list_init(&list);

    FCL_int_ListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);

    FCL_ASSERT(FCL_int_list_append_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_int_list_append_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node1, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node2, FCL_ERROR_GENERIC);
    printf("test_list_append passed.\n");
}

void test_list_prepend() {
    FCL_int_List list;
    FCL_int_list_init(&list);

    FCL_int_ListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);

    FCL_ASSERT(FCL_int_list_prepend_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_int_list_prepend_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node2, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node1, FCL_ERROR_GENERIC);
    printf("test_list_prepend passed.\n");
}

void test_list_remove() {
    FCL_int_List list;
    FCL_int_list_init(&list);

    FCL_int_ListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);

    FCL_int_list_append_node(&list, &node1);
    FCL_int_list_append_node(&list, &node2);
    FCL_ASSERT(FCL_int_list_remove_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node2, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node2, FCL_ERROR_GENERIC);
    printf("test_list_remove passed.\n");
}

void test_list_iteration() {
    FCL_int_List list;
    FCL_int_list_init(&list);

    FCL_int_ListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);

    FCL_int_list_append_node(&list, &node1);
    FCL_int_list_append_node(&list, &node2);

    FCL_int_ListIterator it = FCL_int_list_begin(&list);
    FCL_ASSERT(it.ptr == &node1, FCL_ERROR_GENERIC);
    it = FCL_int_list_iterator_next(it);
    FCL_ASSERT(it.ptr == &node2, FCL_ERROR_GENERIC);
    it = FCL_int_list_iterator_next(it);
    FCL_ASSERT(it.ptr == NULL, FCL_ERROR_GENERIC);
    printf("test_list_iteration passed.\n");
}

void test_list_multiple_removals() {
    FCL_int_List list;
    FCL_int_list_init(&list);

    FCL_int_ListNode node1, node2, node3;
    int value1 = 10, value2 = 20, value3 = 30;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);
    FCL_int_list_node_init(&node3, &value3);

    FCL_int_list_append_node(&list, &node1);
    FCL_int_list_append_node(&list, &node2);
    FCL_int_list_append_node(&list, &node3);
    
    FCL_ASSERT(FCL_int_list_remove_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node1, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node3, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head->next == &node3, FCL_ERROR_GENERIC);
    printf("test_list_multiple_removals passed.\n");
}

void test_list_clear() {
    FCL_int_List list;
    FCL_int_list_init(&list);
    FCL_int_ListNode node1, node2, node3;
    int value1 = 10, value2 = 20, value3 = 30;
    FCL_int_list_node_init(&node1, &value1);
    FCL_int_list_node_init(&node2, &value2);
    FCL_int_list_node_init(&node3, &value3);
    
    FCL_int_list_append_node(&list, &node2);
    FCL_int_list_append_node(&list, &node3);
    FCL_int_list_append_node(&list, &node1);
    
    FCL_int_list_init(&list);
    FCL_ASSERT(list.head == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_list_clear passed.\n");
}

int main() {
    test_list_initialization();
    test_list_append();
    test_list_prepend();
    test_list_remove();
    test_list_iteration();
    test_list_multiple_removals();
    test_list_clear();
    printf("All tests passed!\n");
    return 0;
}