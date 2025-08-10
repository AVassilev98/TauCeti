#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stdbool.h"
#include "stddef.h"

/*
* FCL_list.h requires the following definitions before inclusion
*   - FCL_DLIST_TYPE
*/

#ifndef FCL_DLIST_TYPE
#error  FCL_DLIST_TYPE is not defined -- Required by [FCL_DList, FCL_DListNode, FCL_DListIterator]
#endif

#define FCL_DLIST_NODE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, DListNode)
typedef struct FCL_DLIST_NODE
{
    FCL_DLIST_TYPE data;
    struct FCL_DLIST_NODE *next;
    struct FCL_DLIST_NODE *prev;
} FCL_DLIST_NODE;

#define FCL_DLIST FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, DList)
typedef struct FCL_DLIST
{
    FCL_Allocator *allocator;
    FCL_DLIST_NODE *head;
    FCL_DLIST_NODE *tail;
} FCL_DLIST;

#define FCL_DLIST_ITERATOR FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, DListIterator)
typedef struct FCL_DLIST_ITERATOR
{
    FCL_DLIST_NODE *ptr;
} FCL_DLIST_ITERATOR;

#define FCL_DLIST_INIT FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_init)
static inline FCL_Error FCL_DLIST_INIT(FCL_Allocator *allocator, FCL_DLIST *list);

#define FCL_DLIST_DESTROY FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_destroy)
static inline FCL_Error FCL_DLIST_DESTROY(FCL_DLIST *list);

#define FCL_DLIST_PREPEND_NODE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_prepend_node)
static inline FCL_Error FCL_DLIST_PREPEND_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node);

#define FCL_DLIST_APPEND_NODE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_append_node)
static inline FCL_Error FCL_DLIST_APPEND_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node);

#define FCL_DLIST_INSERT_NODE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_insert_node)
static inline FCL_Error FCL_DLIST_INSERT_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node, FCL_DLIST_ITERATOR iterator);

#define FCL_DLIST_REMOVE_NODE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_remove_node)
static inline FCL_Error FCL_DLIST_REMOVE_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node);

#define FCL_DLIST_PREPEND_DLIST FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_prepend_dlist)
static inline FCL_Error FCL_DLIST_PREPEND_DLIST(FCL_DLIST *list, FCL_DLIST *other);

#define FCL_DLIST_APPEND_DLIST FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_append_dlist)
static inline FCL_Error FCL_DLIST_APPEND_DLIST(FCL_DLIST *list, FCL_DLIST *other);

#define FCL_DLIST_BEGIN FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_begin)
static inline FCL_DLIST_ITERATOR FCL_DLIST_BEGIN(FCL_DLIST *list);

#define FCL_DLIST_END FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_end)
static inline FCL_DLIST_ITERATOR FCL_DLIST_END(FCL_DLIST *list);

#define FCL_DLIST_RBEGIN FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_rbegin)
static inline FCL_DLIST_ITERATOR FCL_DLIST_RBEGIN(FCL_DLIST *list);

#define FCL_DLIST_REND FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_rend)
static inline FCL_DLIST_ITERATOR FCL_DLIST_REND(FCL_DLIST *list);

#define FCL_DLIST_NODE_MAKE FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_node_make)
static inline FCL_DLIST_NODE *FCL_DLIST_NODE_MAKE(FCL_DLIST *list);

#define FCL_DLIST_NODE_DESTROY FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_node_destroy)
static inline FCL_Error FCL_DLIST_NODE_DESTROY(FCL_DLIST *list, FCL_DLIST_NODE *node);

#define FCL_DLIST_ITERATOR_INIT FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_iterator_init)
static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_INIT(FCL_DLIST_NODE *node);

#define FCL_DLIST_ITERATOR_NEXT FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_iterator_next)
static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_NEXT(FCL_DLIST_ITERATOR it);

#define FCL_DLIST_ITERATOR_PREV FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_iterator_prev)
static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_PREV(FCL_DLIST_ITERATOR it);

#define FCL_DLIST_ITERATOR_EQ FCL_NAME_GEN(FCL, FCL_DLIST_TYPE, dlist_iterator_eq)
static inline bool FCL_DLIST_ITERATOR_EQ(FCL_DLIST_ITERATOR it, FCL_DLIST_ITERATOR other);


static inline FCL_Error FCL_DLIST_INIT(FCL_Allocator *allocator, FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(allocator != NULL, FCL_ERROR_NULLPTR);

    *list = (FCL_DLIST) {
        .allocator = allocator,
        .head = NULL,
        .tail = NULL
    };

    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_DESTROY(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);

    FCL_DLIST_NODE *it = list->head;
    while (it != NULL)
    {
        FCL_DLIST_NODE *next = it->next;
        FCL_DLIST_NODE_DESTROY(list, it);
        it = next;
    }

    list->head = NULL;
    list->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_PREPEND_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->head = node;
        list->tail = node;

        node->prev = NULL;
        node->next = NULL;        
    }
    else
    {
        FCL_ASSERT(list->tail != NULL, FCL_ERROR_INVALID_STATE);
        
        list->head->prev = node;
        node->next = list->head;
        
        list->head = node;
        node->prev = NULL;
    }

    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_APPEND_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node->prev == NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(node->next == NULL, FCL_ERROR_INVALID_ARGUMENT);

    if (!list->head)
    {
        FCL_ASSERT(list->tail == NULL, FCL_ERROR_INVALID_STATE);
        list->head = node;
        list->tail = node;

        node->prev = NULL;
        node->next = NULL;        
    }
    else
    {
        FCL_ASSERT(list->tail != NULL, FCL_ERROR_INVALID_STATE);
        list->tail->next = node;
        node->prev = list->tail;

        list->tail = node;
        node->next = NULL;
    }
    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_INSERT_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node, FCL_DLIST_ITERATOR iterator)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node->prev == NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(node->next == NULL, FCL_ERROR_INVALID_ARGUMENT);

    if (list->head == NULL || iterator.ptr == NULL)
    {
        return FCL_DLIST_PREPEND_NODE(list, node);
    }
    else if (iterator.ptr == list->tail)
    {
        return FCL_DLIST_APPEND_NODE(list, node);
    }

    node->next = iterator.ptr->next;
    node->prev = iterator.ptr;

    node->next->prev = node;
    node->prev->next = node;

    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_REMOVE_NODE(FCL_DLIST *list, FCL_DLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(list->head != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    if (list->head == list->tail)
    {
        FCL_ASSERT(node == list->head, FCL_ERROR_INVALID_ARGUMENT);
        list->head = NULL;
        list->tail = NULL;
    }
    else if (node == list->head)
    {
        list->head = node->next;
        list->head->prev = NULL;
    }
    else if (node == list->tail)
    {
        list->tail = list->tail->prev;
        list->tail->next = NULL;
    }
    else
    {
        node->next->prev = node->prev;
        node->prev->next = node->next;
    }

    node->prev = NULL;
    node->next = NULL;
    
    return FCL_OK;
}


static inline FCL_Error FCL_DLIST_PREPEND_DLIST(FCL_DLIST *list, FCL_DLIST *other)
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
    list->head->prev = other->tail;

    list->head = other->head;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_Error FCL_DLIST_APPEND_DLIST(FCL_DLIST *list, FCL_DLIST *other)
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
    other->head->prev = list->tail;

    list->tail = other->tail;

    other->head = NULL;
    other->tail = NULL;

    return FCL_OK;
}

static inline FCL_DLIST_ITERATOR FCL_DLIST_BEGIN(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = list->head,
    };
}

FCL_DLIST_ITERATOR FCL_DLIST_END(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = NULL,
    };
}

static inline FCL_DLIST_ITERATOR FCL_DLIST_RBEGIN(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = list->tail,
    };
}

FCL_DLIST_ITERATOR FCL_DLIST_REND(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = NULL,
    };
}

static inline FCL_DLIST_NODE *FCL_DLIST_NODE_MAKE(FCL_DLIST *list)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);

    FCL_DLIST_NODE *node = (FCL_DLIST_NODE *)FCL_allocator_malloc(list->allocator, sizeof(FCL_DLIST_NODE));
    node->next = NULL;
    node->prev = NULL;

    return node;
}

static FCL_Error FCL_DLIST_NODE_DESTROY(FCL_DLIST *list, FCL_DLIST_NODE *node)
{
    FCL_ASSERT(list != NULL, FCL_ERROR_NULLPTR);
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    FCL_allocator_free(list->allocator, node);
    return FCL_OK;
}

static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_INIT(FCL_DLIST_NODE *node)
{
    FCL_ASSERT(node != NULL, FCL_ERROR_NULLPTR);

    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = node,
    };
}

static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_NEXT(FCL_DLIST_ITERATOR it)
{
    FCL_ASSERT(it.ptr != NULL, FCL_ERROR_NULLPTR);

    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = it.ptr->next,
    };
}

static inline FCL_DLIST_ITERATOR FCL_DLIST_ITERATOR_PREV(FCL_DLIST_ITERATOR it)
{
    FCL_ASSERT(it.ptr != NULL, FCL_ERROR_NULLPTR);

    return (FCL_DLIST_ITERATOR) 
    { 
        .ptr = it.ptr->prev,
    };
}

static inline bool FCL_DLIST_ITERATOR_EQ(FCL_DLIST_ITERATOR it, FCL_DLIST_ITERATOR other)
{
    return it.ptr == other.ptr;
}


#undef FCL_DLIST_INIT
#undef FCL_DLIST_DESTROY
#undef FCL_DLIST_PREPEND_NODE
#undef FCL_DLIST_APPEND_NODE
#undef FCL_DLIST_INSERT_NODE
#undef FCL_DLIST_REMOVE_NODE
#undef FCL_DLIST_PREPEND_DLIST
#undef FCL_DLIST_APPEND_DLIST
#undef FCL_DLIST_BEGIN
#undef FCL_DLIST_END

#undef FCL_DLIST_NODE_SET
#undef FCL_DLIST_NODE_MAKE
#undef FCL_DLIST_NODE_DESTROY

#undef FCL_DLIST_ITERATOR_INIT
#undef FCL_DLIST_ITERATOR_NEXT
#undef FCL_DLIST_ITERATOR_EQ

#undef FCL_DLIST_ITERATOR
#undef FCL_DLIST
#undef FCL_DLIST_NODE
#undef FCL_DLIST_TYPE
