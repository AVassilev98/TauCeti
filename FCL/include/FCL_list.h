#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stdbool.h"
#include "stddef.h"

/*
* FCL_list.h requires the following definitions before inclusion
*   - FCL_LIST_TYPE
*/

#ifndef FCL_LIST_TYPE
#error  FCL_LIST_TYPE is not defined -- Required by [FCL_List, FCL_ListNode, FCL_ListIterator]
#endif

#define FCL_LIST_NODE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, ListNode)
typedef struct FCL_LIST_NODE
{
    FCL_LIST_TYPE data;
    struct FCL_LIST_NODE *next;
} FCL_LIST_NODE;

#define FCL_LIST FCL_NAME_GEN(FCL, FCL_LIST_TYPE, List)
typedef struct FCL_LIST
{
    FCL_LIST_NODE *head;
    FCL_LIST_NODE *tail;
} FCL_LIST;

#define FCL_LIST_ITERATOR FCL_NAME_GEN(FCL, FCL_LIST_TYPE, ListIterator)
typedef struct FCL_LIST_ITERATOR
{
    FCL_LIST_NODE *ptr;
} FCL_LIST_ITERATOR;

#define FCL_LIST_INIT FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_init)
static inline FCL_Error FCL_LIST_INIT(FCL_LIST *list);

#define FCL_LIST_DESTROY FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_destroy)
static inline FCL_Error FCL_LIST_DESTROY(FCL_Allocator *allocator, FCL_LIST *list);

#define FCL_LIST_PREPEND_NODE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_prepend_node)
static inline FCL_Error FCL_LIST_PREPEND_NODE(FCL_LIST *list, FCL_LIST_NODE *node);

#define FCL_LIST_APPEND_NODE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_append_node)
static inline FCL_Error FCL_LIST_APPEND_NODE(FCL_LIST *list, FCL_LIST_NODE *node);

#define FCL_LIST_INSERT_NODE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_insert_node)
static inline FCL_Error FCL_LIST_INSERT_NODE(FCL_LIST *list, FCL_LIST_NODE *node, FCL_LIST_ITERATOR iterator);

#define FCL_LIST_REMOVE_NODE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_remove_node)
static inline FCL_Error FCL_LIST_REMOVE_NODE(FCL_LIST *list, FCL_LIST_NODE *node);

#define FCL_LIST_PREPEND_LIST FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_prepend_list)
static inline FCL_Error FCL_LIST_PREPEND_LIST(FCL_LIST *list, FCL_LIST *other);

#define FCL_LIST_APPEND_LIST FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_append_list)
static inline FCL_Error FCL_LIST_APPEND_LIST(FCL_LIST *list, FCL_LIST *other);

#define FCL_LIST_BEGIN FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_begin)
static inline FCL_LIST_ITERATOR FCL_LIST_BEGIN(FCL_LIST *list);

#define FCL_LIST_END FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_end)
FCL_LIST_ITERATOR FCL_LIST_END(FCL_LIST *list);

#define FCL_LIST_NODE_INIT FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_node_init)
static inline FCL_Error FCL_LIST_NODE_INIT(FCL_LIST_NODE *node, FCL_LIST_TYPE *initData);

#define FCL_LIST_NODE_MAKE FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_node_make)
static inline FCL_LIST_NODE *FCL_LIST_NODE_MAKE(FCL_Allocator *allocator, FCL_LIST_TYPE *initData);

#define FCL_LIST_NODE_DESTROY FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_node_destroy)
static inline FCL_Error FCL_LIST_NODE_DESTROY(FCL_Allocator *allocator, FCL_LIST_NODE *node);

#define FCL_LIST_ITERATOR_INIT FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_iterator_init)
static inline FCL_LIST_ITERATOR FCL_LIST_ITERATOR_INIT(FCL_LIST_NODE *node);

#define FCL_LIST_ITERATOR_NEXT FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_iterator_next)
static inline FCL_LIST_ITERATOR FCL_LIST_ITERATOR_NEXT(FCL_LIST_ITERATOR it);

#define FCL_LIST_ITERATOR_EQ FCL_NAME_GEN(FCL, FCL_LIST_TYPE, list_iterator_eq)
static inline bool FCL_LIST_ITERATOR_EQ(FCL_LIST_ITERATOR it, FCL_LIST_ITERATOR other);


static inline FCL_Error FCL_LIST_INIT(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    list->head = NULL;
    list->tail = NULL;
    return FCL_OK;
}

static inline FCL_Error FCL_LIST_DESTROY(FCL_Allocator *allocator, FCL_LIST *list)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);

    FCL_LIST_NODE *it = list->head;
    while (it != NULL)
    {
        FCL_LIST_NODE *next = it->next;
        FCL_LIST_NODE_DESTROY(allocator, it);
        it = next;
    }

    list->head = NULL;
    list->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_LIST_PREPEND_NODE(FCL_LIST *list, FCL_LIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->tail = node;
    }
    FCL_LIST_NODE *prevHead = list->head;
    node->next = prevHead;
    list->head = node;

    return FCL_OK;
}

static inline FCL_Error FCL_LIST_APPEND_NODE(FCL_LIST *list, FCL_LIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node->next == NULL, FCL_ERROR_INVALID_ARGUMENT);

    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->head = node;
        list->tail = node;
    }
    else
    {
        FCL_ASSERT(list->tail != NULL, FCL_ERROR_INVALID_STATE);
        list->tail->next = node;
        list->tail = node;
    }
    return FCL_OK;
}

static inline FCL_Error FCL_LIST_INSERT_NODE(FCL_LIST *list, FCL_LIST_NODE *node, FCL_LIST_ITERATOR iterator)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node->next == NULL, FCL_ERROR_INVALID_ARGUMENT);

    if (list->head == NULL || iterator.ptr == list->tail)
    {
        return FCL_LIST_APPEND_NODE(list, node);
    }
    FCL_LIST_NODE *tmp = iterator.ptr->next;
    iterator.ptr->next = node;
    node->next = tmp;
    return FCL_OK;
}

static inline FCL_Error FCL_LIST_REMOVE_NODE(FCL_LIST *list, FCL_LIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(list->head != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    FCL_LIST_NODE *it = list->head;

    if (list->head == list->tail)
    {
        FCL_ASSERT(node == list->head, FCL_ERROR_INVALID_ARGUMENT);
        list->head = NULL;
        list->tail = NULL;
        return FCL_OK;
    }
    if (node == list->head)
    {
        list->head = node->next;
        return FCL_OK;
    }

    while(it != NULL && it->next != node)
    {
        it = it->next;
    }
    if (it == NULL)
    {
        return FCL_ERROR_NOT_FOUND;
    }

    it->next = node->next;
    if (node == list->tail)
    {
        list->tail = it;
    }
    return FCL_OK;
}


static inline FCL_Error FCL_LIST_PREPEND_LIST(FCL_LIST *list, FCL_LIST *other)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(other != NULL, FCL_ERROR_NULLPTR);

    if (!other->head)
    {
        FCL_ASSERT(other->tail == NULL, FCL_ERROR_INVALID_STATE);
        return FCL_OK;
    }
    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->head = other->head;
        list->tail = other->tail;
        return FCL_OK;
    }

    other->tail->next = list->head;
    list->head = other->head;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_LIST_APPEND_LIST(FCL_LIST *list, FCL_LIST *other)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(other != NULL, FCL_ERROR_NULLPTR);

    if (!other->head)
    {
        FCL_ASSERT(other->tail == NULL, FCL_ERROR_INVALID_STATE);
        return FCL_OK;
    }
    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->head = other->head;
        list->tail = other->tail;
        return FCL_OK;
    }

    list->tail->next = other->head;
    list->tail = other->tail;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_LIST_ITERATOR FCL_LIST_BEGIN(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_LIST_ITERATOR) 
    { 
        .ptr = list->head,
    };
}

FCL_LIST_ITERATOR FCL_LIST_END(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_LIST_ITERATOR) 
    { 
        .ptr = NULL,
    };
}

static inline FCL_Error FCL_LIST_NODE_INIT(FCL_LIST_NODE *node, FCL_LIST_TYPE *initData)
{
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(initData != NULL, FCL_ERROR_NULLPTR);

    FCL_memcpy(&node->data, initData, sizeof(FCL_LIST_TYPE));
    node->next = NULL;
    return FCL_OK;
}

static inline FCL_LIST_NODE *FCL_LIST_NODE_MAKE(FCL_Allocator *allocator, FCL_LIST_TYPE *initData)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(initData != NULL, FCL_ERROR_NULLPTR);

    FCL_LIST_NODE *node = (FCL_LIST_NODE *)FCL_malloc(allocator, sizeof(FCL_LIST_NODE));
    FCL_ASSERT(FCL_LIST_NODE_INIT(node, initData) == FCL_OK, FCL_ERROR_INVALID_STATE);

    return node;
}

static FCL_Error FCL_LIST_NODE_DESTROY(FCL_Allocator *allocator, FCL_LIST_NODE *node)
{
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    FCL_free(allocator, node);
    return FCL_OK;
}

static inline FCL_LIST_ITERATOR FCL_LIST_ITERATOR_INIT(FCL_LIST_NODE *node)
{
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    return (FCL_LIST_ITERATOR) 
    { 
        .ptr = node,
    };
}

static inline FCL_LIST_ITERATOR FCL_LIST_ITERATOR_NEXT(FCL_LIST_ITERATOR it)
{
    FCL_ASSERT(it.ptr != NULL, FCL_ERROR_NULLPTR);

    return (FCL_LIST_ITERATOR) 
    { 
        .ptr = it.ptr->next,
    };
}

static inline bool FCL_LIST_ITERATOR_EQ(FCL_LIST_ITERATOR it, FCL_LIST_ITERATOR other)
{
    return it.ptr == other.ptr;
}


#undef FCL_LIST_INIT
#undef FCL_LIST_DESTROY
#undef FCL_LIST_PREPEND_NODE
#undef FCL_LIST_APPEND_NODE
#undef FCL_LIST_INSERT_NODE
#undef FCL_LIST_REMOVE_NODE
#undef FCL_LIST_PREPEND_LIST
#undef FCL_LIST_APPEND_LIST
#undef FCL_LIST_BEGIN
#undef FCL_LIST_END

#undef FCL_LIST_NODE_INIT
#undef FCL_LIST_NODE_MAKE
#undef FCL_LIST_NODE_DESTROY

#undef FCL_LIST_ITERATOR_INIT
#undef FCL_LIST_ITERATOR_NEXT
#undef FCL_LIST_ITERATOR_EQ

#undef FCL_LIST_ITERATOR
#undef FCL_LIST
#undef FCL_LIST_NODE
#undef FCL_LIST_TYPE
