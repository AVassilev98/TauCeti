#include "tests_common.h"
#include "FCL_allocator.h"
#include <stdio.h>

#define FCL_DLIST_TYPE int
#include "FCL_dlist.h"

/* Helper: allocate an array of dynamically created nodes with given values */
static FCL_int_DListNode *make_node(FCL_int_DList *list, int v) {
    FCL_int_DListNode *node = FCL_int_dlist_node_make(list);
    node->data = v;
    return node;
}

/* ===== Basic lifecycle ===== */

static void test_init_destroy_empty() {
    FCL_int_DList list;
    FCL_ASSERT(FCL_int_dlist_init(&g_genericAllocator, &list) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == NULL && list.tail == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_int_dlist_destroy(&list) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == NULL && list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_init_destroy_empty passed.\n");
}

static void test_destroy_nonempty() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);
    FCL_int_dlist_append_node(&list, make_node(&list, 1));
    FCL_int_dlist_append_node(&list, make_node(&list, 2));
    FCL_int_dlist_append_node(&list, make_node(&list, 3));
    FCL_ASSERT(FCL_int_dlist_destroy(&list) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(list.head == NULL && list.tail == NULL, FCL_ERROR_GENERIC);
    printf("test_destroy_nonempty passed.\n");
}

/* ===== Append / Prepend ===== */

static void test_append_sequence() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *a = make_node(&list, 1);
    FCL_int_DListNode *b = make_node(&list, 2);
    FCL_int_DListNode *c = make_node(&list, 3);

    FCL_int_dlist_append_node(&list, a);
    FCL_ASSERT(list.head == a && list.tail == a, FCL_ERROR_GENERIC);
    FCL_int_dlist_append_node(&list, b);
    FCL_int_dlist_append_node(&list, c);

    FCL_ASSERT(list.head == a && list.tail == c, FCL_ERROR_GENERIC);
    FCL_ASSERT(a->next == b && b->next == c && c->next == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(c->prev == b && b->prev == a && a->prev == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_append_sequence passed.\n");
}

static void test_prepend_sequence() {
    /* This test exposes the bug in FCL_LIST_PREPEND_NODE */
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *a = make_node(&list, 1);
    FCL_int_DListNode *b = make_node(&list, 2);
    FCL_int_DListNode *c = make_node(&list, 3);

    FCL_int_dlist_prepend_node(&list, a);
    FCL_ASSERT(list.head == a && list.tail == a, FCL_ERROR_GENERIC);

    FCL_int_dlist_prepend_node(&list, b);
    FCL_int_dlist_prepend_node(&list, c);

    /* Expected correct linkage: c <-> b <-> a */
    FCL_ASSERT(list.head == c && list.tail == a, FCL_ERROR_GENERIC);
    FCL_ASSERT(c->next == b && b->next == a && a->next == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(a->prev == b && b->prev == c && c->prev == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_prepend_sequence passed.\n");
}

/* ===== Insert ===== */

static void test_insert_empty_with_null_iterator() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *n = make_node(&list, 42);
    FCL_int_DListIterator endIt = FCL_int_dlist_end(&list);
    FCL_int_dlist_insert_node(&list, n, endIt); /* behaves like prepend on empty */

    FCL_ASSERT(list.head == n && list.tail == n, FCL_ERROR_GENERIC);
    FCL_ASSERT(n->prev == NULL && n->next == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_insert_empty_with_null_iterator passed.\n");
}

static void test_insert_after_head_and_tail() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *a = make_node(&list, 1);
    FCL_int_DListNode *b = make_node(&list, 2);
    FCL_int_DListNode *c = make_node(&list, 3);
    FCL_int_DListNode *d = make_node(&list, 4);

    FCL_int_dlist_append_node(&list, a);
    FCL_int_dlist_append_node(&list, c);

    /* Insert b after a (iterator at a) */
    FCL_int_DListIterator itA = FCL_int_dlist_iterator_init(a);
    FCL_int_dlist_insert_node(&list, b, itA);
    /* Insert d after current tail (iterator at tail=c) -> append */
    FCL_int_DListIterator itTail = FCL_int_dlist_iterator_init(c);
    FCL_int_dlist_insert_node(&list, d, itTail);

    /* Expected order: a, b, c, d */
    FCL_ASSERT(list.head == a && list.tail == d, FCL_ERROR_GENERIC);
    FCL_ASSERT(a->next == b && b->next == c && c->next == d && d->next == NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(d->prev == c && c->prev == b && b->prev == a && a->prev == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_insert_after_head_and_tail passed.\n");
}

static void test_insert_with_null_iterator_nonempty() {
    /* Insert at head when iterator.ptr == NULL */
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *a = make_node(&list, 1);
    FCL_int_DListNode *b = make_node(&list, 2);
    FCL_int_dlist_append_node(&list, a);

    FCL_int_DListIterator nullIt = FCL_int_dlist_end(&list);
    FCL_int_dlist_insert_node(&list, b, nullIt); /* should prepend b */

    FCL_ASSERT(list.head == b && list.tail == a, FCL_ERROR_GENERIC);
    FCL_ASSERT(b->next == a && a->prev == b, FCL_ERROR_GENERIC);
    FCL_ASSERT(b->prev == NULL && a->next == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_insert_with_null_iterator_nonempty passed.\n");
}

/* ===== Removal ===== */

static void test_remove_only_node() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);
    FCL_int_DListNode *n = make_node(&list, 9);
    FCL_int_dlist_append_node(&list, n);

    FCL_int_dlist_remove_node(&list, n);
    FCL_ASSERT(list.head == NULL && list.tail == NULL, FCL_ERROR_GENERIC);
    FCL_int_dlist_destroy(&list);
    printf("test_remove_only_node passed.\n");
}

static void test_remove_head_tail_middle() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);

    FCL_int_DListNode *a = make_node(&list, 1);
    FCL_int_DListNode *b = make_node(&list, 2);
    FCL_int_DListNode *c = make_node(&list, 3);
    FCL_int_DListNode *d = make_node(&list, 4);
    FCL_int_dlist_append_node(&list, a);
    FCL_int_dlist_append_node(&list, b);
    FCL_int_dlist_append_node(&list, c);
    FCL_int_dlist_append_node(&list, d);

    /* Remove head */
    FCL_int_dlist_remove_node(&list, a);
    FCL_ASSERT(list.head == b && b->prev == NULL, FCL_ERROR_GENERIC);
    /* Remove tail */
    FCL_int_dlist_remove_node(&list, d);
    FCL_ASSERT(list.tail == c && c->next == NULL, FCL_ERROR_GENERIC);
    /* Remove middle (b) */
    FCL_int_dlist_remove_node(&list, b);
    FCL_ASSERT(list.head == c && list.tail == c, FCL_ERROR_GENERIC);
    FCL_ASSERT(c->prev == NULL && c->next == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&list);
    printf("test_remove_head_tail_middle passed.\n");
}

/* ===== DList merging ===== */

static void test_append_dlist_nonempty_into_nonempty() {
    FCL_int_DList a, b;
    FCL_int_dlist_init(&g_genericAllocator, &a);
    FCL_int_dlist_init(&g_genericAllocator, &b);

    FCL_int_DListNode *a1 = make_node(&a, 1);
    FCL_int_DListNode *a2 = make_node(&a, 2);
    FCL_int_DListNode *b1 = make_node(&b, 3);
    FCL_int_DListNode *b2 = make_node(&b, 4);

    FCL_int_dlist_append_node(&a, a1);
    FCL_int_dlist_append_node(&a, a2);
    FCL_int_dlist_append_node(&b, b1);
    FCL_int_dlist_append_node(&b, b2);

    FCL_int_dlist_append_dlist(&a, &b);

    FCL_ASSERT(a.head == a1 && a.tail == b2, FCL_ERROR_GENERIC);
    FCL_ASSERT(a2->next == b1 && b1->prev == a2, FCL_ERROR_GENERIC);
    FCL_ASSERT(b1->next == b2 && b2->prev == b1, FCL_ERROR_GENERIC);
    FCL_ASSERT(b.head == NULL && b.tail == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&a);
    FCL_int_dlist_destroy(&b);
    printf("test_append_dlist_nonempty_into_nonempty passed.\n");
}

static void test_append_dlist_into_empty() {
    FCL_int_DList a, b;
    FCL_int_dlist_init(&g_genericAllocator, &a);
    FCL_int_dlist_init(&g_genericAllocator, &b);

    FCL_int_dlist_append_node(&b, make_node(&b, 5));
    FCL_int_dlist_append_node(&b, make_node(&b, 6));

    FCL_int_dlist_append_dlist(&a, &b);
    FCL_ASSERT(a.head && a.tail, FCL_ERROR_GENERIC);
    FCL_ASSERT(b.head == NULL && b.tail == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&a);
    FCL_int_dlist_destroy(&b);
    printf("test_append_dlist_into_empty passed.\n");
}

static void test_prepend_dlist_nonempty_into_nonempty() {
    /* Exposes bug in FCL_LIST_PREPEND_LIST (missing head->prev fix) */
    FCL_int_DList a, b;
    FCL_int_dlist_init(&g_genericAllocator, &a);
    FCL_int_dlist_init(&g_genericAllocator, &b);

    FCL_int_DListNode *a1 = make_node(&a, 1);
    FCL_int_DListNode *a2 = make_node(&a, 2);
    FCL_int_DListNode *b1 = make_node(&b, 3);
    FCL_int_DListNode *b2 = make_node(&b, 4);

    FCL_int_dlist_append_node(&a, a1);
    FCL_int_dlist_append_node(&a, a2);
    FCL_int_dlist_append_node(&b, b1);
    FCL_int_dlist_append_node(&b, b2);

    FCL_int_dlist_prepend_dlist(&a, &b);

    /* Expected order: b1, b2, a1, a2 */
    FCL_ASSERT(a.head == b1 && a.tail == a2, FCL_ERROR_GENERIC);
    FCL_ASSERT(b2->next == a1 && a1->prev == b2, FCL_ERROR_GENERIC);
    FCL_ASSERT(b1->next == b2 && b2->prev == b1, FCL_ERROR_GENERIC);
    FCL_ASSERT(a1->next == a2 && a2->prev == a1, FCL_ERROR_GENERIC);
    FCL_ASSERT(b.head == NULL && b.tail == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&a);
    FCL_int_dlist_destroy(&b);
    printf("test_prepend_dlist_nonempty_into_nonempty passed.\n");
}

static void test_prepend_dlist_into_empty() {
    FCL_int_DList a, b;
    FCL_int_dlist_init(&g_genericAllocator, &a);
    FCL_int_dlist_init(&g_genericAllocator, &b);

    FCL_int_dlist_append_node(&b, make_node(&b, 7));
    FCL_int_dlist_append_node(&b, make_node(&b, 8));

    FCL_int_dlist_prepend_dlist(&a, &b);
    FCL_ASSERT(a.head && a.tail, FCL_ERROR_GENERIC);
    FCL_ASSERT(b.head == NULL && b.tail == NULL, FCL_ERROR_GENERIC);

    FCL_int_dlist_destroy(&a);
    FCL_int_dlist_destroy(&b);
    printf("test_prepend_dlist_into_empty passed.\n");
}

/* ===== Iterators ===== */

static void test_iterator_traversal_and_eq() {
    FCL_int_DList list;
    FCL_int_dlist_init(&g_genericAllocator, &list);
    FCL_int_dlist_append_node(&list, make_node(&list, 10));
    FCL_int_dlist_append_node(&list, make_node(&list, 20));
    FCL_int_dlist_append_node(&list, make_node(&list, 30));

    FCL_int_DListIterator it = FCL_int_dlist_begin(&list);
    FCL_int_DListIterator endIt = FCL_int_dlist_end(&list);

    int expected[] = {10,20,30};
    int idx = 0;
    while (!FCL_int_dlist_iterator_eq(it, endIt)) {
        FCL_ASSERT(it.ptr->data == expected[idx++], FCL_ERROR_GENERIC);
        it = FCL_int_dlist_iterator_next(it);
    }
    FCL_ASSERT(idx == 3, FCL_ERROR_GENERIC);
    FCL_int_dlist_destroy(&list);
    printf("test_iterator_traversal_and_eq passed.\n");
}

/* ===== MAIN ===== */

int main(void) {
    test_init_destroy_empty();
    test_destroy_nonempty();

    test_append_sequence();
    test_prepend_sequence();

    test_insert_empty_with_null_iterator();
    test_insert_after_head_and_tail();
    test_insert_with_null_iterator_nonempty();

    test_remove_only_node();
    test_remove_head_tail_middle();

    test_append_dlist_nonempty_into_nonempty();
    test_append_dlist_into_empty();
    test_prepend_dlist_nonempty_into_nonempty();
    test_prepend_dlist_into_empty();

    test_iterator_traversal_and_eq();

    printf("Doubly linked list tests completed.\n");
    return 0;
}
