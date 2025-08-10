#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "FCL_bitvector.h"

#define FCL_HASH_MAP_LOAD_FACTOR 4ULL

/*
* FCL_hashmap.h requires the following definitions before inclusion
*   - FCL_HASH_MAP_KEY_TYPE
*   - FCL_HASH_MAP_VALUE_TYPE
*   - FCL_HASH_MAP_HASH_FUNC
*   - FCL_HASH_MAP_EQUALITY_FUNC
*/

#ifndef FCL_HASH_MAP_KEY_TYPE
#error  FCL_HASH_MAP_KEY_TYPE is not defined -- Required by [FCL_Hashmap]
#endif
#ifndef FCL_HASH_MAP_VALUE_TYPE
#error  FCL_HASH_MAP_VALUE_TYPE is not defined -- Required by [FCL_Hashmap]
#endif
#ifndef FCL_HASH_MAP_HASH_FUNC
#error  FCL_HASH_MAP_HASH_FUNC is not defined -- Required by [FCL_Hashmap]
#endif
uint64_t FCL_HASH_MAP_HASH_FUNC(FCL_HASH_MAP_KEY_TYPE *key);

#ifndef FCL_HASH_MAP_EQUALITY_FUNC
#error  FCL_HASH_MAP_EQUALITY_FUNC is not defined -- Required by [FCL_Hashmap]
#endif
bool FCL_HASH_MAP_EQUALITY_FUNC(FCL_HASH_MAP_KEY_TYPE *a, FCL_HASH_MAP_KEY_TYPE *b);

#ifndef FCL_HASH_MAP_KEY_COPY_FUNC
#define FCL_HASH_MAP_KEY_COPY_FUNC hash_map_copy_key_trivial
static inline void hash_map_copy_key_trivial(FCL_HASH_MAP_KEY_TYPE *dst, FCL_HASH_MAP_KEY_TYPE *src) { FCL_memcpy(dst, src, sizeof(FCL_HASH_MAP_KEY_TYPE)); }
#endif
void FCL_HASH_MAP_KEY_COPY_FUNC(FCL_HASH_MAP_KEY_TYPE *dst, FCL_HASH_MAP_KEY_TYPE *src);

#ifndef FCL_HASH_MAP_VALUE_COPY_FUNC
#define FCL_HASH_MAP_VALUE_COPY_FUNC hash_map_copy_value_trivial
static inline void hash_map_copy_value_trivial(FCL_HASH_MAP_VALUE_TYPE *dst, FCL_HASH_MAP_VALUE_TYPE *src) { FCL_memcpy(dst, src, sizeof(FCL_HASH_MAP_VALUE_TYPE)); }
#endif
void FCL_HASH_MAP_VALUE_COPY_FUNC(FCL_HASH_MAP_VALUE_TYPE *dst, FCL_HASH_MAP_VALUE_TYPE *src);

#ifndef FCL_HASH_MAP_KEY_DESTROY_FUNC
#define FCL_HASH_MAP_KEY_DESTROY_FUNC hash_map_destroy_key_trivial
static inline void hash_map_destroy_key_trivial(FCL_HASH_MAP_KEY_TYPE *key) {}
#endif
void FCL_HASH_MAP_KEY_DESTROY_FUNC(FCL_HASH_MAP_KEY_TYPE *key);

#ifndef FCL_HASH_MAP_VALUE_DESTROY_FUNC
#define FCL_HASH_MAP_VALUE_DESTROY_FUNC hash_map_destroy_value_trivial
static inline void hash_map_destroy_value_trivial(FCL_HASH_MAP_VALUE_TYPE *val) {}
#endif
void FCL_HASH_MAP_VALUE_DESTROY_FUNC(FCL_HASH_MAP_VALUE_TYPE *val);

#define FCL_HASH_MAP_NODE FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, HashMapNode)
typedef struct FCL_HASH_MAP_NODE
{
    FCL_HASH_MAP_KEY_TYPE key;
    FCL_HASH_MAP_VALUE_TYPE value;
} FCL_HASH_MAP_NODE;

#define FCL_HASH_MAP FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, HashMap)
typedef struct FCL_HASH_MAP
{
    FCL_Allocator *allocator;
    size_t capacity;
    size_t size;
    FCL_BitVector allocated;
    FCL_HASH_MAP_NODE *elements;
} FCL_HASH_MAP;

#define FCL_HASH_MAP_ITERATOR FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, HashMapIterator)
typedef struct FCL_HASH_MAP_ITERATOR
{
    FCL_HASH_MAP *hashmap;
    size_t index;
} FCL_HASH_MAP_ITERATOR;

#define FCL_HASH_MAP_IT_BEGIN FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_iterator_begin)
static inline FCL_HASH_MAP_ITERATOR FCL_HASH_MAP_IT_BEGIN(FCL_HASH_MAP *hashmap)
{
    size_t index = SIZE_MAX;
    FCL_Error status = FCL_bitvector_get_next_set(&hashmap->allocated, 0, &index);
    if (status != FCL_OK)
    {
        index = SIZE_MAX;
    }

    return (FCL_HASH_MAP_ITERATOR) {
        .hashmap = hashmap,
        .index = index,
    };
}
#define FCL_HASH_MAP_IT_END FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_iterator_end)
static inline FCL_HASH_MAP_ITERATOR FCL_HASH_MAP_IT_END(FCL_HASH_MAP *hashmap)
{
    return (FCL_HASH_MAP_ITERATOR) {
        .hashmap = hashmap,
        .index = SIZE_MAX,
    };
}

#define FCL_HASH_MAP_IT_NEXT FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_iterator_next)
static inline FCL_HASH_MAP_ITERATOR FCL_HASH_MAP_IT_NEXT(FCL_HASH_MAP *hashmap, FCL_HASH_MAP_ITERATOR it)
{
    size_t index = SIZE_MAX;
    FCL_Error status = FCL_bitvector_get_next_set(&hashmap->allocated, it.index + 1, &index);
    if (status != FCL_OK)
    {
        index = SIZE_MAX;
    }

    return (FCL_HASH_MAP_ITERATOR) {
        .hashmap = hashmap,
        .index = index,
    };
}

#define FCL_HASH_MAP_IT_EQUAL FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_iterator_equal)
static inline bool FCL_HASH_MAP_IT_EQUAL(FCL_HASH_MAP_ITERATOR itA, FCL_HASH_MAP_ITERATOR itB)
{
    return (itA.hashmap == itB.hashmap) &&
           (itA.index == itB.index);
}

#define FCL_HASH_MAP_IT_GET FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_iterator_get)
static inline FCL_HASH_MAP_NODE *FCL_HASH_MAP_IT_GET(FCL_HASH_MAP_ITERATOR it)
{
    return &it.hashmap->elements[it.index];
}

#define FCL_HASH_MAP_HASH FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_hash)
static inline size_t FCL_HASH_MAP_HASH(FCL_HASH_MAP *hashmap, FCL_HASH_MAP_KEY_TYPE *key)
{
    return FCL_HASH_MAP_HASH_FUNC(key) & FCL_BIT_MASK_64(FCL_ctz(hashmap->capacity));
}

#define FCL_HASH_MAP_INIT FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_init)
static inline FCL_Error FCL_HASH_MAP_INIT(FCL_Allocator *allocator, FCL_HASH_MAP *hashmap, size_t capacity)
{
    static size_t minimumCapacity = 256;
    size_t loadFactorCapacity = capacity * FCL_HASH_MAP_LOAD_FACTOR; // ensure we can fit N elements without resizing
    size_t hashmapCapacity = FCL_MAX(minimumCapacity, loadFactorCapacity);
    size_t clz = FCL_clz(hashmapCapacity - 1);
    size_t bitWidth = FCL_NUM_BITS(uint64_t) - clz;
    size_t hashmapCapacityP2 = FCL_BIT_SET(bitWidth);

    FCL_Error status = FCL_OK;

    FCL_HASH_MAP_NODE *elements = NULL;

    FCL_BitVector bv;
    status = FCL_bitvector_init(allocator, &bv, hashmapCapacityP2);
    if (status != FCL_OK)
    {
        status = FCL_ERROR_ALLOC_FAILED;
        goto cleanup;
    }
    elements = (FCL_HASH_MAP_NODE *)FCL_allocator_malloc(allocator, sizeof(FCL_HASH_MAP_NODE) * hashmapCapacityP2);
    if (elements == NULL)
    {
        status = FCL_ERROR_ALLOC_FAILED;
        goto cleanup;
    }

cleanup:
    if (status != FCL_OK)
    {
        FCL_bitvector_destroy(&hashmap->allocated);
        if (elements)
        {
            FCL_allocator_free(allocator, elements);
        }
    }
    else
    {
        *hashmap = (FCL_HASH_MAP)
        {
            .allocator = allocator,
            .capacity = hashmapCapacityP2,
            .size = 0,
            .allocated = bv,
            .elements = elements,
        };
    }

    return status;
}

#define FCL_HASH_MAP_DESTROY FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_destroy)
static inline FCL_Error FCL_HASH_MAP_DESTROY(FCL_HASH_MAP *hashmap)
{
    FCL_Error status = FCL_OK;
    FCL_allocator_free(hashmap->allocator, hashmap->elements);
    status = FCL_bitvector_destroy(&hashmap->allocated);
    hashmap->allocator = NULL;
    hashmap->elements = NULL;
    hashmap->capacity = 0;
    hashmap->size = 0;

    return status;
}

#define FCL_HASH_MAP_GET_FREE_IDX FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_get_free_idx)
static inline FCL_Error FCL_HASH_MAP_GET_FREE_IDX(FCL_HASH_MAP *hashmap, size_t startIdx, size_t *index)
{
    size_t freeIndex = SIZE_MAX;
    FCL_Error findStatus = FCL_OK;
    findStatus = FCL_bitvector_get_next_cleared(&hashmap->allocated, startIdx, &freeIndex);

    // wraparound case
    if (findStatus != FCL_OK)
    {
        findStatus = FCL_bitvector_get_next_cleared(&hashmap->allocated, 0, &freeIndex);
        freeIndex += hashmap->capacity;
    }

    // Could not find an entry
    if (findStatus != FCL_OK)
    {
        return findStatus;
    }

    *index = freeIndex;
    return FCL_OK;
}

#define FCL_HASH_MAP_GET_FREE_IDX_PREV FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_get_free_idx_prev)
static inline FCL_Error FCL_HASH_MAP_GET_FREE_IDX_PREV(FCL_HASH_MAP *hashmap, size_t endIndex, size_t *index)
{
    size_t freeIndex = SIZE_MAX;
    FCL_Error findStatus = FCL_OK;
    findStatus = FCL_bitvector_get_prev_cleared(&hashmap->allocated, endIndex, &freeIndex);

    // wraparound case
    if (findStatus != FCL_OK)
    {
        findStatus = FCL_bitvector_get_prev_cleared(&hashmap->allocated, hashmap->capacity, &freeIndex);
    }

    // Could not find an entry
    if (findStatus != FCL_OK)
    {
        return findStatus;
    }

    *index = freeIndex;
    return FCL_OK;
}


#define FCL_HASH_MAP_RESIZE FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_resize)
static inline FCL_Error FCL_HASH_MAP_RESIZE(FCL_HASH_MAP *hashmap);

#define FCL_HASH_MAP_PUT FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_put)
static inline FCL_Error FCL_HASH_MAP_PUT(FCL_HASH_MAP *hashmap, FCL_HASH_MAP_KEY_TYPE *key, FCL_HASH_MAP_VALUE_TYPE *val)
{
    size_t placeIndex = FCL_HASH_MAP_HASH(hashmap, key);
    size_t freeIndex = SIZE_MAX;
    size_t finalIndex = SIZE_MAX;
    FCL_Error status = FCL_OK;
    uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashmap->capacity));

    status = FCL_HASH_MAP_GET_FREE_IDX(hashmap, placeIndex, &freeIndex);
    if (status != FCL_OK)
    {
        return status;
    }

    for (finalIndex = placeIndex; finalIndex < freeIndex; finalIndex++)
    {
        FCL_HASH_MAP_NODE *elem = &hashmap->elements[finalIndex & capacityBitMask];
        if (FCL_HASH_MAP_EQUALITY_FUNC(&elem->key, key))
        {
            break;
        }
    }
    finalIndex &= capacityBitMask;

    FCL_HASH_MAP_KEY_DESTROY_FUNC(&hashmap->elements[finalIndex].key);
    FCL_HASH_MAP_VALUE_DESTROY_FUNC(&hashmap->elements[finalIndex].value);
    FCL_HASH_MAP_KEY_COPY_FUNC(&hashmap->elements[finalIndex].key, key);
    FCL_HASH_MAP_VALUE_COPY_FUNC(&hashmap->elements[finalIndex].value, val);

    bool isOccupied = false;
    status = FCL_bitvector_get(&hashmap->allocated, finalIndex, &isOccupied);
    if (!isOccupied)
    {
        status = FCL_bitvector_set(&hashmap->allocated, finalIndex, true);
        hashmap->size++;
    }

    if (status != FCL_OK) { return status; }
    
    if (hashmap->size * FCL_HASH_MAP_LOAD_FACTOR > hashmap->capacity)
    {
        status = FCL_HASH_MAP_RESIZE(hashmap);
    }

    return status;
}

#define FCL_HASH_MAP_GET FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_get)
static inline FCL_Error FCL_HASH_MAP_GET(FCL_HASH_MAP *hashmap, FCL_HASH_MAP_KEY_TYPE *key, FCL_HASH_MAP_NODE **out)
{
    if (key == NULL)
    {
        *out = NULL;
        return FCL_ERROR_INVALID_ARGUMENT;
    }

    size_t placeIndex = FCL_HASH_MAP_HASH(hashmap, key);
    FCL_Error status = FCL_OK;
    uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashmap->capacity));

    size_t finalIndex = placeIndex; 
    bool isOccupied = true;
    FCL_bitvector_get(&hashmap->allocated, finalIndex & capacityBitMask, &isOccupied);
    if (status != FCL_OK)
    {
        return status;
    }
    while (isOccupied)
    {
        FCL_HASH_MAP_NODE *elem = &hashmap->elements[finalIndex & capacityBitMask];
        if (FCL_HASH_MAP_EQUALITY_FUNC(&elem->key, key))
        {
            *out = elem;
            return FCL_OK;
        }
        finalIndex++;
        status = FCL_bitvector_get(&hashmap->allocated, finalIndex & capacityBitMask, &isOccupied);
        if (status != FCL_OK)
        {
            return status;
        }
    }

    return FCL_ERROR_NOT_FOUND;
}

#define FCL_HASH_MAP_REMOVE FCL_KV_NAME_GEN(FCL, FCL_HASH_MAP_KEY_TYPE, FCL_HASH_MAP_VALUE_TYPE, hashmap_remove)
static inline FCL_Error FCL_HASH_MAP_REMOVE(FCL_HASH_MAP *hashmap, FCL_HASH_MAP_KEY_TYPE *key)
{
    FCL_Error status = FCL_OK;
    FCL_HASH_MAP_NODE *node = NULL;
    uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashmap->capacity));
    size_t freeIndexPrev = SIZE_MAX;
    size_t freeIndexNext = SIZE_MAX;

    status = FCL_HASH_MAP_GET(hashmap, key, &node);
    if (status != FCL_OK)
    {
        return status;
    }
    size_t removeNodeIndex = ((uintptr_t)node - (uintptr_t)hashmap->elements) / sizeof(FCL_HASH_MAP_NODE);

    status = FCL_HASH_MAP_GET_FREE_IDX_PREV(hashmap, removeNodeIndex, &freeIndexPrev);
    if (status != FCL_OK)
    {
        return status;
    }

    status = FCL_HASH_MAP_GET_FREE_IDX(hashmap, removeNodeIndex, &freeIndexNext);
    if (status != FCL_OK)
    {
        return status;
    }

    size_t minReplacementIndex = (freeIndexPrev + 1) & capacityBitMask;
    size_t maxReplacementIndex = removeNodeIndex;
    size_t candidateReplacementIndex = SIZE_MAX;
    size_t emptyNodeIndex = removeNodeIndex;
    do {
        candidateReplacementIndex = SIZE_MAX;
        for (size_t i = emptyNodeIndex + 1; i < freeIndexNext; i++)
        {
            uint64_t actualIdx = i & capacityBitMask;
            size_t keyIndex = FCL_HASH_MAP_HASH(hashmap, &hashmap->elements[actualIdx].key);

            bool inRange = false;
            if (minReplacementIndex <= maxReplacementIndex)
            {
                inRange = (keyIndex >= minReplacementIndex && keyIndex <= maxReplacementIndex);
            }
            else
            {
                inRange = (keyIndex >= minReplacementIndex || keyIndex <= maxReplacementIndex);
            }

            if (inRange)
            {
                candidateReplacementIndex = i;
            }
        }
        if (candidateReplacementIndex != SIZE_MAX)
        {
            size_t maskedEmptyIndex = emptyNodeIndex & capacityBitMask;
            size_t maskedCandidateIndex = candidateReplacementIndex & capacityBitMask;
            FCL_HASH_MAP_KEY_DESTROY_FUNC(&hashmap->elements[maskedEmptyIndex].key);
            FCL_HASH_MAP_VALUE_DESTROY_FUNC(&hashmap->elements[maskedEmptyIndex].value);
            FCL_HASH_MAP_KEY_COPY_FUNC(&hashmap->elements[maskedEmptyIndex].key, &hashmap->elements[maskedCandidateIndex].key);
            FCL_HASH_MAP_VALUE_COPY_FUNC(&hashmap->elements[maskedEmptyIndex].value, &hashmap->elements[maskedCandidateIndex].value);

            emptyNodeIndex = candidateReplacementIndex;
            maxReplacementIndex = candidateReplacementIndex & capacityBitMask;
        }
    } while(candidateReplacementIndex != SIZE_MAX);

    FCL_HASH_MAP_KEY_DESTROY_FUNC(&hashmap->elements[emptyNodeIndex & capacityBitMask].key);
    FCL_HASH_MAP_VALUE_DESTROY_FUNC(&hashmap->elements[emptyNodeIndex & capacityBitMask].value);
    FCL_bitvector_set(&hashmap->allocated, emptyNodeIndex & capacityBitMask, false);

    hashmap->size--;

    return status;
}


static inline FCL_Error FCL_HASH_MAP_RESIZE(FCL_HASH_MAP *hashmap)
{
    size_t newCapacity = hashmap->capacity << 1;

    uint64_t setIndex = 0;

    FCL_HASH_MAP newHashMap = {};
    FCL_Error status = FCL_HASH_MAP_INIT(hashmap->allocator, &newHashMap, newCapacity);
    if (status != FCL_OK)
    {
        return status;
    }

    while (FCL_bitvector_get_next_set(&hashmap->allocated, setIndex, &setIndex) == FCL_OK)
    {
        FCL_HASH_MAP_NODE *elem = &hashmap->elements[setIndex];
        FCL_HASH_MAP_PUT(&newHashMap, &elem->key, &elem->value);
        setIndex++;
    }

    FCL_HASH_MAP_DESTROY(hashmap);
    FCL_memcpy(hashmap, &newHashMap, sizeof(FCL_HASH_MAP));

    return FCL_OK;
}


#undef FCL_HASH_MAP_ITERATOR
#undef FCL_HASH_MAP_NODE
#undef FCL_HASH_MAP

#undef FCL_HASH_MAP_IT_BEGIN
#undef FCL_HASH_MAP_IT_END
#undef FCL_HASH_MAP_IT_NEXT
#undef FCL_HASH_MAP_IT_EQUAL
#undef FCL_HASH_MAP_IT_GET

#undef FCL_HASH_MAP_HASH
#undef FCL_HASH_MAP_INIT
#undef FCL_HASH_MAP_DESTROY
#undef FCL_HASH_MAP_GET_FREE_IDX
#undef FCL_HASH_MAP_GET_FREE_IDX_PREV
#undef FCL_HASH_MAP_RESIZE
#undef FCL_HASH_MAP_PUT
#undef FCL_HASH_MAP_GET
#undef FCL_HASH_MAP_REMOVE

#undef FCL_HASH_MAP_KEY_TYPE
#undef FCL_HASH_MAP_VALUE_TYPE
#undef FCL_HASH_MAP_HASH_FUNC
#undef FCL_HASH_MAP_EQUALITY_FUNC
#undef FCL_HASH_MAP_KEY_COPY_FUNC
#undef FCL_HASH_MAP_VALUE_COPY_FUNC
#undef FCL_HASH_MAP_KEY_DESTROY_FUNC
#undef FCL_HASH_MAP_VALUE_DESTROY_FUNC

#undef FCL_HASH_MAP_LOAD_FACTOR