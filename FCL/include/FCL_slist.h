#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stdbool.h"
#include "stddef.h"

/*
* FCL_list.h requires the following definitions before inclusion
*   - FCL_SLIST_TYPE
*/

#ifndef FCL_SLIST_TYPE
#error  FCL_SLIST_TYPE is not defined -- Required by [FCL_List, FCL_ListNode, FCL_ListIterator]
#endif

#define FCL_SLIST_NODE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, SListNode)
typedef struct FCL_SLIST_NODE
{
    FCL_SLIST_TYPE data;
    struct FCL_SLIST_NODE *next;
} FCL_SLIST_NODE;

#define FCL_LIST FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, SList)
typedef struct FCL_LIST
{
    FCL_Allocator *allocator;
    FCL_SLIST_NODE *head;
    FCL_SLIST_NODE *tail;
} FCL_LIST;

#define FCL_SLIST_ITERATOR FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, SListIterator)
typedef struct FCL_SLIST_ITERATOR
{
    FCL_SLIST_NODE *ptr;
} FCL_SLIST_ITERATOR;

#define FCL_SLIST_INIT FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_init)
static inline FCL_Error FCL_SLIST_INIT(FCL_Allocator *allocator, FCL_LIST *list);

#define FCL_SLIST_DESTROY FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_destroy)
static inline FCL_Error FCL_SLIST_DESTROY(FCL_LIST *list);

#define FCL_SLIST_PREPEND_NODE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_prepend_node)
static inline FCL_Error FCL_SLIST_PREPEND_NODE(FCL_LIST *list, FCL_SLIST_NODE *node);

#define FCL_SLIST_APPEND_NODE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_append_node)
static inline FCL_Error FCL_SLIST_APPEND_NODE(FCL_LIST *list, FCL_SLIST_NODE *node);

#define FCL_SLIST_INSERT_NODE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_insert_node)
static inline FCL_Error FCL_SLIST_INSERT_NODE(FCL_LIST *list, FCL_SLIST_NODE *node, FCL_SLIST_ITERATOR iterator);

#define FCL_SLIST_REMOVE_NODE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_remove_node)
static inline FCL_Error FCL_SLIST_REMOVE_NODE(FCL_LIST *list, FCL_SLIST_NODE *node);

#define FCL_SLIST_PREPEND_LIST FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_prepend_slist)
static inline FCL_Error FCL_SLIST_PREPEND_LIST(FCL_LIST *list, FCL_LIST *other);

#define FCL_SLIST_APPEND_LIST FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_append_slist)
static inline FCL_Error FCL_SLIST_APPEND_LIST(FCL_LIST *list, FCL_LIST *other);

#define FCL_SLIST_BEGIN FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_begin)
static inline FCL_SLIST_ITERATOR FCL_SLIST_BEGIN(FCL_LIST *list);

#define FCL_SLIST_END FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_end)
static inline FCL_SLIST_ITERATOR FCL_SLIST_END(FCL_LIST *list);

#define FCL_SLIST_NODE_SET FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_node_init)
static inline FCL_Error FCL_SLIST_NODE_SET(FCL_SLIST_NODE *node, FCL_SLIST_TYPE *initData);

#define FCL_SLIST_NODE_MAKE FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_node_make)
static inline FCL_SLIST_NODE *FCL_SLIST_NODE_MAKE(FCL_LIST *list, FCL_SLIST_TYPE *initData);

#define FCL_SLIST_NODE_DESTROY FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_node_destroy)
static inline FCL_Error FCL_SLIST_NODE_DESTROY(FCL_LIST *list, FCL_SLIST_NODE *node);

#define FCL_SLIST_ITERATOR_INIT FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_iterator_init)
static inline FCL_SLIST_ITERATOR FCL_SLIST_ITERATOR_INIT(FCL_SLIST_NODE *node);

#define FCL_SLIST_ITERATOR_NEXT FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_iterator_next)
static inline FCL_SLIST_ITERATOR FCL_SLIST_ITERATOR_NEXT(FCL_SLIST_ITERATOR it);

#define FCL_SLIST_ITERATOR_EQ FCL_NAME_GEN(FCL, FCL_SLIST_TYPE, slist_iterator_eq)
static inline bool FCL_SLIST_ITERATOR_EQ(FCL_SLIST_ITERATOR it, FCL_SLIST_ITERATOR other);


static inline FCL_Error FCL_SLIST_INIT(FCL_Allocator *allocator, FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);

    *list = (FCL_LIST) {
        .allocator = allocator,
        .head = NULL,
        .tail = NULL
    };

    return FCL_OK;
}

static inline FCL_Error FCL_SLIST_DESTROY(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);

    FCL_SLIST_NODE *it = list->head;
    while (it != NULL)
    {
        FCL_SLIST_NODE *next = it->next;
        FCL_SLIST_NODE_DESTROY(list, it);
        it = next;
    }

    list->head = NULL;
    list->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_SLIST_PREPEND_NODE(FCL_LIST *list, FCL_SLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->tail = node;
    }
    FCL_SLIST_NODE *prevHead = list->head;
    node->next = prevHead;
    list->head = node;

    return FCL_OK;
}

static inline FCL_Error FCL_SLIST_APPEND_NODE(FCL_LIST *list, FCL_SLIST_NODE *node)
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

static inline FCL_Error FCL_SLIST_INSERT_NODE(FCL_LIST *list, FCL_SLIST_NODE *node, FCL_SLIST_ITERATOR iterator)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node->next == NULL, FCL_ERROR_INVALID_ARGUMENT);

    if (list->head == NULL || iterator.ptr == NULL)
    {
        return FCL_SLIST_PREPEND_NODE(list, node);
    }
    else if (iterator.ptr == list->tail)
    {
        return FCL_SLIST_APPEND_NODE(list, node);
    }
    FCL_SLIST_NODE *tmp = iterator.ptr->next;
    iterator.ptr->next = node;
    node->next = tmp;
    return FCL_OK;
}

static inline FCL_Error FCL_SLIST_REMOVE_NODE(FCL_LIST *list, FCL_SLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(list->head != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    FCL_SLIST_NODE *it = list->head;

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

    node->next = NULL;
    return FCL_OK;
}


static inline FCL_Error FCL_SLIST_PREPEND_LIST(FCL_LIST *list, FCL_LIST *other)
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
        other->head = NULL;
        other->tail = NULL;
        return FCL_OK;
    }

    other->tail->next = list->head;
    list->head = other->head;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_SLIST_APPEND_LIST(FCL_LIST *list, FCL_LIST *other)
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
        other->head = NULL;
        other->tail = NULL;
        return FCL_OK;
    }

    list->tail->next = other->head;
    list->tail = other->tail;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_SLIST_ITERATOR FCL_SLIST_BEGIN(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_SLIST_ITERATOR) 
    { 
        .ptr = list->head,
    };
}

static inline FCL_SLIST_ITERATOR FCL_SLIST_END(FCL_LIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_SLIST_ITERATOR) 
    { 
        .ptr = NULL,
    };
}

static inline FCL_Error FCL_SLIST_NODE_SET(FCL_SLIST_NODE *node, FCL_SLIST_TYPE *initData)
{
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(initData != NULL, FCL_ERROR_NULLPTR);

    FCL_memcpy(&node->data, initData, sizeof(FCL_SLIST_TYPE));
    node->next = NULL;
    return FCL_OK;
}

static inline FCL_SLIST_NODE *FCL_SLIST_NODE_MAKE(FCL_LIST *list, FCL_SLIST_TYPE *initData)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(initData != NULL, FCL_ERROR_NULLPTR);

    FCL_SLIST_NODE *node = (FCL_SLIST_NODE *)FCL_allocator_malloc(list->allocator, sizeof(FCL_SLIST_NODE));
    FCL_ASSERT(FCL_SLIST_NODE_SET(node, initData) == FCL_OK, FCL_ERROR_INVALID_STATE);

    return node;
}

static FCL_Error FCL_SLIST_NODE_DESTROY(FCL_LIST *list, FCL_SLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    FCL_allocator_free(list->allocator, node);
    return FCL_OK;
}

static inline FCL_SLIST_ITERATOR FCL_SLIST_ITERATOR_INIT(FCL_SLIST_NODE *node)
{
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    return (FCL_SLIST_ITERATOR) 
    { 
        .ptr = node,
    };
}

static inline FCL_SLIST_ITERATOR FCL_SLIST_ITERATOR_NEXT(FCL_SLIST_ITERATOR it)
{
    FCL_ASSERT(it.ptr != NULL, FCL_ERROR_NULLPTR);

    return (FCL_SLIST_ITERATOR) 
    { 
        .ptr = it.ptr->next,
    };
}

static inline bool FCL_SLIST_ITERATOR_EQ(FCL_SLIST_ITERATOR it, FCL_SLIST_ITERATOR other)
{
    return it.ptr == other.ptr;
}


#undef FCL_SLIST_INIT
#undef FCL_SLIST_DESTROY
#undef FCL_SLIST_PREPEND_NODE
#undef FCL_SLIST_APPEND_NODE
#undef FCL_SLIST_INSERT_NODE
#undef FCL_SLIST_REMOVE_NODE
#undef FCL_SLIST_PREPEND_LIST
#undef FCL_SLIST_APPEND_LIST
#undef FCL_SLIST_BEGIN
#undef FCL_SLIST_END

#undef FCL_SLIST_NODE_SET
#undef FCL_SLIST_NODE_MAKE
#undef FCL_SLIST_NODE_DESTROY

#undef FCL_SLIST_ITERATOR_INIT
#undef FCL_SLIST_ITERATOR_NEXT
#undef FCL_SLIST_ITERATOR_EQ

#undef FCL_SLIST_ITERATOR
#undef FCL_LIST
#undef FCL_SLIST_NODE
#undef FCL_SLIST_TYPE
