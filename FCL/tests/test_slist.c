#include "tests_common.h"
#include "FCL_macros.h"
#include "FCL_allocator.h"
#include <stdio.h>

#define FCL_SLIST_TYPE int
#include "FCL_slist.h"

void test_slist_initialization() {
    FCL_int_SList list;
    FCL_ASSERT(FCL_int_slist_init(&g_genericAllocator, &list) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_slist_initialization passed.\n");
}

void test_slist_append() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);

    FCL_int_SListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);

    FCL_ASSERT(FCL_int_slist_append_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_int_slist_append_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node1, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node2, FCL_ERROR_GENERIC);
    printf("test_slist_append passed.\n");
}

void test_slist_prepend() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);

    FCL_int_SListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);

    FCL_ASSERT(FCL_int_slist_prepend_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_int_slist_prepend_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node2, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node1, FCL_ERROR_GENERIC);
    printf("test_slist_prepend passed.\n");
}

void test_slist_remove() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);

    FCL_int_SListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);

    FCL_int_slist_append_node(&list, &node1);
    FCL_int_slist_append_node(&list, &node2);
    FCL_ASSERT(FCL_int_slist_remove_node(&list, &node1) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node2, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node2, FCL_ERROR_GENERIC);
    printf("test_slist_remove passed.\n");
}

void test_slist_iteration() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);

    FCL_int_SListNode node1, node2;
    int value1 = 10, value2 = 20;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);

    FCL_int_slist_append_node(&list, &node1);
    FCL_int_slist_append_node(&list, &node2);

    FCL_int_SListIterator it = FCL_int_slist_begin(&list);
    FCL_ASSERT(it.ptr == &node1, FCL_ERROR_GENERIC);
    it = FCL_int_slist_iterator_next(it);
    FCL_ASSERT(it.ptr == &node2, FCL_ERROR_GENERIC);
    it = FCL_int_slist_iterator_next(it);
    FCL_ASSERT(it.ptr == NULL, FCL_ERROR_GENERIC);
    printf("test_slist_iteration passed.\n");
}

void test_slist_multiple_removals() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);

    FCL_int_SListNode node1, node2, node3;
    int value1 = 10, value2 = 20, value3 = 30;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);
    FCL_int_slist_node_init(&node3, &value3);

    FCL_int_slist_append_node(&list, &node1);
    FCL_int_slist_append_node(&list, &node2);
    FCL_int_slist_append_node(&list, &node3);
    
    FCL_ASSERT(FCL_int_slist_remove_node(&list, &node2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == &node1, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == &node3, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head->next == &node3, FCL_ERROR_GENERIC);
    printf("test_slist_multiple_removals passed.\n");
}

void test_slist_clear() {
    FCL_int_SList list;
    FCL_int_slist_init(&g_genericAllocator, &list);
    FCL_int_SListNode node1, node2, node3;
    int value1 = 10, value2 = 20, value3 = 30;
    FCL_int_slist_node_init(&node1, &value1);
    FCL_int_slist_node_init(&node2, &value2);
    FCL_int_slist_node_init(&node3, &value3);
    
    FCL_int_slist_append_node(&list, &node2);
    FCL_int_slist_append_node(&list, &node3);
    FCL_int_slist_append_node(&list, &node1);
    
    FCL_int_slist_init(&g_genericAllocator, &list);
    FCL_ASSERT(list.head == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_slist_clear passed.\n");
}

int main() {
    test_slist_initialization();
    test_slist_append();
    test_slist_prepend();
    test_slist_remove();
    test_slist_iteration();
    test_slist_multiple_removals();
    test_slist_clear();
    printf("All tests passed!\n");
    return 0;
}