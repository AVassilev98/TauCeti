#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "stddef.h"
#include "stdbool.h"

/*
* FCL_handle.h requires the following definitions before inclusion
*   - FCL_HANDLE_TYPE
*/

#ifndef FCL_HANDLE_TYPE
#error  FCL_HANDLE_TYPE is not defined -- Required by [FCL_Handle]
#endif

#define FCL_HANDLE_INVALID_GENERATION 0
#define FCL_HANDLE_INITIAL_GENERATION 1

#define FCL_HANDLE FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, Handle)
typedef struct FCL_HANDLE
{
    size_t generation;
    size_t handleIdx;
} FCL_HANDLE;

#define FCL_HANDLE_NODE FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, HandleNode)
typedef struct FCL_HANDLE_NODE
{
    FCL_HANDLE_TYPE elem;
    size_t generation;
} FCL_HANDLE_NODE;

#define FCL_HANDLE_CREATE FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_create)
static inline FCL_HANDLE FCL_HANDLE_CREATE(FCL_HANDLE_NODE *pArray, size_t index)
{
    return (FCL_HANDLE) {
        .handleIdx = index,
        .generation = pArray[index].generation,
    };
}

#define FCL_HANDLE_INVALIDATE FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_invalidate)
static inline void FCL_HANDLE_INVALIDATE(FCL_HANDLE *handle)
{
    handle->generation = FCL_HANDLE_INVALID_GENERATION;
}

#define FCL_HANDLE_VALID FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_valid)
static inline bool FCL_HANDLE_VALID(FCL_HANDLE handle, FCL_HANDLE_NODE *node)
{
    return handle.generation == node->generation;
}

#define FCL_HANDLE_NODE_GET FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_node_get)
static inline FCL_HANDLE_TYPE *FCL_HANDLE_NODE_GET(FCL_HANDLE_NODE *pArray, FCL_HANDLE handle)
{
    FCL_HANDLE_NODE *node = &pArray[handle.handleIdx];
    return FCL_HANDLE_VALID(handle, node) ? &node->elem : NULL;
}

#define FCL_HANDLE_NODE_SET FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_node_set)
static inline FCL_Error FCL_HANDLE_NODE_SET(FCL_HANDLE_NODE *pArray, FCL_HANDLE handle, FCL_HANDLE_TYPE *value)
{
    FCL_HANDLE_NODE *node = &pArray[handle.handleIdx];
    if (!FCL_HANDLE_VALID(handle, node))
    {
        return FCL_ERROR_INVALID_ARGUMENT;
    }

    FCL_memcpy(&node->elem, value, sizeof(FCL_HANDLE_TYPE));
    return FCL_OK;
}

#define FCL_HANDLE_NODE_INVALIDATE_ALL_HANDLES FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_node_invalidate_all_handles)
static inline FCL_Error FCL_HANDLE_NODE_INVALIDATE_ALL_HANDLES(FCL_HANDLE_NODE *node)
{
    node->generation++;
    return FCL_OK;
}

#define FCL_HANDLE_NODE_RESET_GEN FCL_NAME_GEN(FCL, FCL_HANDLE_TYPE, handle_nodes_reset)
static inline FCL_Error FCL_HANDLE_NODE_RESET_GEN(FCL_HANDLE_NODE *node)
{
    node->generation = FCL_HANDLE_INITIAL_GENERATION;
    return FCL_OK;
}


#undef FCL_HANDLE_CREATE
#undef FCL_HANDLE_INVALIDATE
#undef FCL_HANDLE_VALID

#undef FCL_HANDLE_NODE_GET
#undef FCL_HANDLE_NODE_SET
#undef FCL_HANDLE_NODE_INVALIDATE_ALL_HANDLES
#undef FCL_HANDLE_NODE_RESET_GEN

#undef FCL_HANDLE
#undef FCL_HANDLE_NODE
