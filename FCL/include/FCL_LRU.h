#include "FCL_allocator.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stddef.h"
#include "stdbool.h"

/*
* FCL_handle.h requires the following definitions before inclusion
*   - FCL_LRU_KEY_TYPE
*   - FCL_LRU_VALUE_TYPE
*   - FCL_LRU_HASH_FUNC
*   - FCL_LRU_EQUALITY_FUNC
*/

#ifndef FCL_LRU_KEY_TYPE
#error  FCL_LRU_KEY_TYPE is not defined -- Required by [FCL_LRU]
#endif
#ifndef FCL_LRU_VALUE_TYPE
#error  FCL_LRU_VALUE_TYPE is not defined -- Required by [FCL_LRU]
#endif
#ifndef FCL_LRU_HASH_FUNC
#error  FCL_LRU_HASH_FUNC is not defined -- Required by [FCL_LRU]
#endif
#ifndef FCL_LRU_EQUALITY_FUNC
#error  FCL_LRU_EQUALITY_FUNC is not defined -- Required by [FCL_LRU]
#endif

#ifndef FCL_LRU_KEY_MOVE_FUNC
#define FCL_LRU_KEY_MOVE_FUNC LRU_copy_key_trivial
static inline void LRU_copy_key_trivial(FCL_LRU_KEY_TYPE *dst, const FCL_LRU_KEY_TYPE *src) { FCL_memcpy(dst, src, sizeof(FCL_LRU_KEY_TYPE)); }
#endif
static inline void FCL_LRU_KEY_MOVE_FUNC(FCL_LRU_KEY_TYPE *dst, const FCL_LRU_KEY_TYPE *src);

#ifndef FCL_LRU_VALUE_MOVE_FUNC
#define FCL_LRU_VALUE_MOVE_FUNC LRU_copy_value_trivial
static inline void LRU_copy_value_trivial(FCL_LRU_VALUE_TYPE *dst, const FCL_LRU_VALUE_TYPE *src) { FCL_memcpy(dst, src, sizeof(FCL_LRU_VALUE_TYPE)); }
#endif
static inline void FCL_LRU_VALUE_MOVE_FUNC(FCL_LRU_VALUE_TYPE *dst, const FCL_LRU_VALUE_TYPE *src);

#ifndef FCL_LRU_KEY_DESTROY_FUNC
#define FCL_LRU_KEY_DESTROY_FUNC LRU_destroy_key_trivial
static inline void LRU_destroy_key_trivial(FCL_LRU_KEY_TYPE *key) {}
#endif
static inline void FCL_LRU_KEY_DESTROY_FUNC(FCL_LRU_KEY_TYPE *key);

#ifndef FCL_LRU_VALUE_DESTROY_FUNC
#define FCL_LRU_VALUE_DESTROY_FUNC LRU_destroy_value_trivial
static inline void LRU_destroy_value_trivial(FCL_LRU_VALUE_TYPE *val) {}
#endif
void FCL_LRU_VALUE_DESTROY_FUNC(FCL_LRU_VALUE_TYPE *val);

#ifndef FCL_LRU_NODE_EVICTABLE_FUNC
#define FCL_LRU_NODE_EVICTABLE_FUNC FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_node_evictable)
static inline bool FCL_LRU_NODE_EVICTABLE_FUNC(FCL_LRU_VALUE_TYPE *node) { return true; }
#endif
bool FCL_LRU_NODE_EVICTABLE_FUNC(FCL_LRU_VALUE_TYPE *node);

#define FCL_LRU_NODE FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRUNode)
typedef struct FCL_LRU_NODE
{
    FCL_LRU_KEY_TYPE key;
    FCL_LRU_VALUE_TYPE val;
} FCL_LRU_NODE;

#define FCL_DLIST_TYPE FCL_LRU_NODE
#include "FCL_dlist.h"

#define FCL_LRU_ITERATOR FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRUIterator)
typedef struct FCL_NAME_GEN(FCL, FCL_LRU_NODE, DListIterator) FCL_LRU_ITERATOR;

#define FCL_HASH_MAP_KEY_TYPE       FCL_LRU_KEY_TYPE
#define FCL_HASH_MAP_VALUE_TYPE     FCL_LRU_ITERATOR
#define FCL_HASH_MAP_HASH_FUNC      FCL_LRU_HASH_FUNC
#define FCL_HASH_MAP_EQUALITY_FUNC  FCL_LRU_EQUALITY_FUNC
#include "FCL_hashmap.h"


#define FCL_LRU FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU)
typedef struct FCL_LRU
{
    FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, HashMap) hashmap;
    FCL_NAME_GEN(FCL, FCL_LRU_NODE, DList) dlist; 
    FCL_Allocator *allocator;
    size_t size;
    size_t capacity;
} FCL_LRU;

#define FCL_LRU_ITERATOR_BEGIN FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_begin)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_BEGIN(FCL_LRU *LRU) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_begin)(&LRU->dlist); }

#define FCL_LRU_ITERATOR_END FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_end)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_END(FCL_LRU *LRU) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_end)(&LRU->dlist); }

#define FCL_LRU_ITERATOR_RBEGIN FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_rbegin)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_RBEGIN(FCL_LRU *LRU) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_rbegin)(&LRU->dlist); }

#define FCL_LRU_ITERATOR_REND FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_rend)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_REND(FCL_LRU *LRU) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_rend)(&LRU->dlist); }

#define FCL_LRU_ITERATOR_NEXT FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_next)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_NEXT(FCL_LRU_ITERATOR it) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_iterator_next)(it); }

#define FCL_LRU_ITERATOR_PREV FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_prev)
static inline FCL_LRU_ITERATOR FCL_LRU_ITERATOR_PREV(FCL_LRU_ITERATOR it) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_iterator_prev)(it); }

#define FCL_LRU_ITERATOR_EQ FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_eq)
static inline bool FCL_LRU_ITERATOR_EQ(FCL_LRU_ITERATOR it, FCL_LRU_ITERATOR other) { return FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_iterator_eq)(it, other); }

#define FCL_LRU_ITERATOR_GET FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_iterator_get)
static inline FCL_LRU_NODE *FCL_LRU_ITERATOR_GET(FCL_LRU_ITERATOR it) { return &it.ptr->data; }

#define FCL_LRU_INIT FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_init)
static inline FCL_Error FCL_LRU_INIT(FCL_Allocator *allocator, FCL_LRU *LRU, size_t capacity)
{
    FCL_Error status = FCL_OK;
    FCL_Error hashMapStatus = FCL_OK;
    FCL_Error dlistStatus = FCL_OK;

    hashMapStatus = FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, hashmap_init)(allocator, &LRU->hashmap, capacity);
    status = hashMapStatus;
    if (hashMapStatus != FCL_OK) { goto error; }

    dlistStatus = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_init)(allocator, &LRU->dlist);
    status = dlistStatus;
    if (dlistStatus != FCL_OK) { goto error; }

    LRU->allocator = allocator;
    LRU->size = 0;
    LRU->capacity = capacity;

error:
    if (status != FCL_OK)
    {
        if (hashMapStatus == FCL_OK)
        {
            FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, hashmap_destroy)(&LRU->hashmap);
        }
        if (dlistStatus == FCL_OK)
        {
            FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_destroy)(&LRU->dlist);
        }
    }
    return status;
}

#define FCL_LRU_GET FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_get)
static inline FCL_Error FCL_LRU_GET(FCL_LRU *LRU, FCL_LRU_KEY_TYPE *key, FCL_LRU_NODE **out)
{
    if (key == NULL || out == NULL) { return FCL_ERROR_INVALID_ARGUMENT; }

    FCL_Error status = FCL_OK;
    FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, HashMapNode) *node = NULL;
    status = FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, hashmap_get)(&LRU->hashmap, key, &node);
    if (status != FCL_OK) { return status; }
    FCL_LRU_ITERATOR iterator = node->value;

    status = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_remove_node)(&LRU->dlist, iterator.ptr);
    if (status != FCL_OK) { return status; }
    status = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_append_node)(&LRU->dlist, iterator.ptr);
    if (status != FCL_OK) { return status; }
    
    *out = &iterator.ptr->data;
    return FCL_OK;
}

#define FCL_LRU_PUT FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_VALUE_TYPE, LRU_put)
static inline FCL_Error FCL_LRU_PUT(FCL_LRU *LRU, FCL_LRU_KEY_TYPE *key, FCL_LRU_VALUE_TYPE *value)
{
    FCL_Error status = FCL_OK;
    if (key == NULL || value == NULL) { return FCL_ERROR_INVALID_ARGUMENT; }

    FCL_LRU_NODE *node = NULL;
    FCL_Error found = FCL_LRU_GET(LRU, key, &node);
    if (found == FCL_OK)
    {
        FCL_LRU_VALUE_DESTROY_FUNC(&node->val);
        FCL_LRU_VALUE_MOVE_FUNC(&node->val, value);
        return FCL_OK;
    }

    if (LRU->size == LRU->capacity)
    {
        status = FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, hashmap_remove)(&LRU->hashmap, &LRU->dlist.head->data.key);
        if (status != FCL_OK) { return status; }
    }
    else
    {
        FCL_NAME_GEN(FCL, FCL_LRU_NODE, DListNode) *newNode = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_node_make)(&LRU->dlist);
        if (newNode == NULL) { return FCL_ERROR_ALLOC_FAILED; }
        status = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_prepend_node)(&LRU->dlist, newNode);
        if (status != FCL_OK)
        {
            FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_node_destroy)(&LRU->dlist, newNode);
            return status;
        }
    }

    FCL_NAME_GEN(FCL, FCL_LRU_NODE, DListNode) *listNode = LRU->dlist.head;
    do
    {
        status = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_remove_node)(&LRU->dlist, listNode);
        if (status != FCL_OK) { return status; }
        status = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_append_node)(&LRU->dlist, listNode);
        if (status != FCL_OK) { return status; }
    } while(FCL_LRU_NODE_EVICTABLE_FUNC(&listNode->data.val) == false);

    FCL_LRU_KEY_DESTROY_FUNC(&listNode->data.key);
    FCL_LRU_KEY_MOVE_FUNC(&listNode->data.key, key);

    FCL_LRU_VALUE_DESTROY_FUNC(&listNode->data.val);
    FCL_LRU_VALUE_MOVE_FUNC(&listNode->data.val, value);

    FCL_NAME_GEN(FCL, FCL_LRU_NODE, DListIterator) it = FCL_NAME_GEN(FCL, FCL_LRU_NODE, dlist_iterator_init)(listNode);
    status = FCL_KV_NAME_GEN(FCL, FCL_LRU_KEY_TYPE, FCL_LRU_ITERATOR, hashmap_put)(&LRU->hashmap, key, &it);
    if (status != FCL_OK) { return status; }
    if (LRU->size < LRU->capacity) { LRU->size++; }

    return FCL_OK;
}

#undef FCL_LRU_NODE
#undef FCL_LRU_ITERATOR
#undef FCL_LRU

#undef FCL_LRU_ITERATOR_BEGIN
#undef FCL_LRU_ITERATOR_END
#undef FCL_LRU_ITERATOR_RBEGIN
#undef FCL_LRU_ITERATOR_REND
#undef FCL_LRU_ITERATOR_NEXT
#undef FCL_LRU_ITERATOR_PREV
#undef FCL_LRU_ITERATOR_EQ
#undef FCL_LRU_ITERATOR_GET

#undef FCL_LRU_INIT
#undef FCL_LRU_GET
#undef FCL_LRU_PUT

#undef FCL_LRU_KEY_TYPE
#undef FCL_LRU_VALUE_TYPE
#undef FCL_LRU_HASH_FUNC
#undef FCL_LRU_EQUALITY_FUNC
#undef FCL_LRU_KEY_MOVE_FUNC
#undef FCL_LRU_VALUE_MOVE_FUNC
#undef FCL_LRU_KEY_DESTROY_FUNC
#undef FCL_LRU_VALUE_DESTROY_FUNC
#undef FCL_LRU_NODE_EVICTABLE_FUNC
