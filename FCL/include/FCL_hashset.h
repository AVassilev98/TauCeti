#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "FCL_bitvector.h"

#define FCL_HASH_SET_LOAD_FACTOR 4ULL

/*
* FCL_hashset.h requires the following definitions before inclusion
*   - FCL_HASH_SET_KEY_TYPE
*   - FCL_HASH_SET_HASH_FUNC
*   - FCL_HASH_SET_EQUALITY_FUNC
*/

#ifndef FCL_HASH_SET_KEY_TYPE
#error  FCL_HASH_SET_KEY_TYPE is not defined -- Required by [FCL_Hashmap]
#endif
#ifndef FCL_HASH_SET_HASH_FUNC
#error  FCL_HASH_SET_HASH_FUNC is not defined -- Required by [FCL_Hashmap]
#endif
#ifndef FCL_HASH_SET_EQUALITY_FUNC
#error  FCL_HASH_SET_EQUALITY_FUNC is not defined -- Required by [FCL_Hashmap]
#endif

uint64_t FCL_HASH_SET_HASH_FUNC(const FCL_HASH_SET_KEY_TYPE *key);
bool FCL_HASH_SET_EQUALITY_FUNC(const FCL_HASH_SET_KEY_TYPE *a, const FCL_HASH_SET_KEY_TYPE *b);

#define FCL_HASH_SET FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, HashSet)
typedef struct FCL_HASH_SET
{
    FCL_Allocator *allocator;
    size_t capacity;
    size_t size;
    FCL_BitVector *allocated;
    FCL_HASH_SET_KEY_TYPE *elements;
} FCL_HASH_SET;

#define FCL_HASH_SET_ITERATOR FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, HashSetIterator)
typedef struct FCL_HASH_SET_ITERATOR
{
    const FCL_HASH_SET *hashset;
    size_t index;
} FCL_HASH_SET_ITERATOR;

#define FCL_HASH_SET_IT_BEGIN FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_iterator_begin)
static inline FCL_HASH_SET_ITERATOR FCL_HASH_SET_IT_BEGIN(const FCL_HASH_SET *hashset)
{
    size_t index = SIZE_MAX;
    FCL_Error status = FCL_bitvector_get_next_set(hashset->allocated, 0, &index);
    if (status != FCL_OK)
    {
        index = SIZE_MAX;
    }

    return (FCL_HASH_SET_ITERATOR) {
        .hashset = hashset,
        .index = index,
    };
}
#define FCL_HASH_SET_IT_END FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_iterator_end)
static inline FCL_HASH_SET_ITERATOR FCL_HASH_SET_IT_END(const FCL_HASH_SET *hashset)
{
    return (FCL_HASH_SET_ITERATOR) {
        .hashset = hashset,
        .index = SIZE_MAX,
    };
}

#define FCL_HASH_SET_IT_NEXT FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_iterator_next)
static inline FCL_HASH_SET_ITERATOR FCL_HASH_SET_IT_NEXT(const FCL_HASH_SET *hashset, FCL_HASH_SET_ITERATOR it)
{
    size_t index = SIZE_MAX;
    FCL_Error status = FCL_bitvector_get_next_set(hashset->allocated, it.index + 1, &index);
    if (status != FCL_OK)
    {
        index = SIZE_MAX;
    }

    return (FCL_HASH_SET_ITERATOR) {
        .hashset = hashset,
        .index = index,
    };
}

#define FCL_HASH_SET_IT_EQUAL FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_iterator_equal)
static inline bool FCL_HASH_SET_IT_EQUAL(FCL_HASH_SET_ITERATOR itA, FCL_HASH_SET_ITERATOR itB)
{
    return (itA.hashset == itB.hashset) &&
           (itA.index == itB.index);
}

#define FCL_HASH_SET_IT_GET FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_iterator_get)
static inline FCL_HASH_SET_KEY_TYPE *FCL_HASH_SET_IT_GET(FCL_HASH_SET_ITERATOR it)
{
    return &it.hashset->elements[it.index];
}

#define FCL_HASH_SET_HASH FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_hash)
static inline size_t FCL_HASH_SET_HASH(FCL_HASH_SET *hashset, const FCL_HASH_SET_KEY_TYPE *key)
{
    return FCL_HASH_SET_HASH_FUNC(key) & FCL_BIT_MASK_64(FCL_ctz(hashset->capacity));
}

#define FCL_HASH_SET_INIT FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_init)
static inline FCL_Error FCL_HASH_SET_INIT(FCL_Allocator *allocator, FCL_HASH_SET *hashset, size_t capacity)
{
    static const size_t minimumCapacity = 256;
    const size_t loadFactorCapacity = capacity * FCL_HASH_SET_LOAD_FACTOR; // ensure we can fit N elements without resizing
    const size_t hashsetCapacity = FCL_MAX(minimumCapacity, loadFactorCapacity);
    const size_t clz = FCL_clz(hashsetCapacity - 1);
    const size_t bitWidth = FCL_NUM_BITS(uint64_t) - clz;
    const size_t hashsetCapacityP2 = FCL_BIT_SET(bitWidth);

    FCL_Error status = FCL_OK;

    FCL_HASH_SET_KEY_TYPE *elements = NULL;
    FCL_BitVector *allocated = NULL;

    allocated = FCL_bitvector_init(allocator, hashsetCapacityP2);
    if (allocated == NULL)
    {
        status = FCL_ERROR_ALLOC_FAILED;
        goto cleanup;
    }
    elements = (FCL_HASH_SET_KEY_TYPE *)FCL_allocator_malloc(allocator, sizeof(FCL_HASH_SET_KEY_TYPE) * hashsetCapacityP2);
    if (elements == NULL)
    {
        status = FCL_ERROR_ALLOC_FAILED;
        goto cleanup;
    }

cleanup:
    if (status != FCL_OK)
    {
        if (allocated)
        {
            FCL_bitvector_destroy(allocated);
        }
        if (elements)
        {
            FCL_allocator_free(allocator, elements);
        }
    }
    else
    {
        *hashset = (FCL_HASH_SET)
        {
            .allocator = allocator,
            .capacity = hashsetCapacityP2,
            .size = 0,
            .allocated = allocated,
            .elements = elements,
        };
    }

    return status;
}

#define FCL_HASH_SET_DESTROY FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_destroy)
static inline FCL_Error FCL_HASH_SET_DESTROY(FCL_HASH_SET *hashset)
{
    FCL_Error status = FCL_OK;
    FCL_allocator_free(hashset->allocator, hashset->elements);
    status = FCL_bitvector_destroy(hashset->allocated);
    hashset->allocator = NULL;
    hashset->allocated = NULL;
    hashset->elements = NULL;
    hashset->capacity = 0;
    hashset->size = 0;

    return status;
}

#define FCL_HASH_SET_GET_FREE_IDX FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_SET_KEY_TYPE, FCL_HASH_SET_VALUE_TYPE, hashset_get_free_idx)
static inline FCL_Error FCL_HASH_SET_GET_FREE_IDX(FCL_HASH_SET *hashset, size_t startIdx, size_t *index)
{
    size_t freeIndex = SIZE_MAX;
    FCL_Error findStatus = FCL_OK;
    findStatus = FCL_bitvector_get_next_cleared(hashset->allocated, startIdx, &freeIndex);

    // wraparound case
    if (findStatus != FCL_OK)
    {
        findStatus = FCL_bitvector_get_next_cleared(hashset->allocated, 0, &freeIndex);
        freeIndex += hashset->capacity;
    }

    // Could not find an entry
    if (findStatus != FCL_OK)
    {
        return findStatus;
    }

    *index = freeIndex;
    return FCL_OK;
}

#define FCL_HASH_SET_GET_FREE_IDX_PREV FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_SET_KEY_TYPE, FCL_HASH_SET_VALUE_TYPE, hashset_get_free_idx_prev)
static inline FCL_Error FCL_HASH_SET_GET_FREE_IDX_PREV(FCL_HASH_SET *hashset, size_t endIndex, size_t *index)
{
    size_t freeIndex = SIZE_MAX;
    FCL_Error findStatus = FCL_OK;
    findStatus = FCL_bitvector_get_prev_cleared(hashset->allocated, endIndex, &freeIndex);

    // wraparound case
    if (findStatus != FCL_OK)
    {
        findStatus = FCL_bitvector_get_prev_cleared(hashset->allocated, hashset->capacity, &freeIndex);
    }

    // Could not find an entry
    if (findStatus != FCL_OK)
    {
        return findStatus;
    }

    *index = freeIndex;
    return FCL_OK;
}


#define FCL_HASH_SET_RESIZE FCL_KV_NAME_GEN(_internal_FCL, FCL_HASH_SET_KEY_TYPE, FCL_HASH_SET_VALUE_TYPE, hashset_resize)
static inline FCL_Error FCL_HASH_SET_RESIZE(FCL_HASH_SET *hashset);

#define FCL_HASH_SET_PUT FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_put)
static inline FCL_Error FCL_HASH_SET_PUT(FCL_HASH_SET *hashset, const FCL_HASH_SET_KEY_TYPE *key)
{
    size_t placeIndex = FCL_HASH_SET_HASH(hashset, key);
    size_t freeIndex = SIZE_MAX;
    size_t finalIndex = SIZE_MAX;
    FCL_Error status = FCL_OK;
    uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashset->capacity));

    status = FCL_HASH_SET_GET_FREE_IDX(hashset, placeIndex, &freeIndex);
    if (status != FCL_OK)
    {
        return status;
    }

    for (finalIndex = placeIndex; finalIndex < freeIndex; finalIndex++)
    {
        FCL_HASH_SET_KEY_TYPE *elem = &hashset->elements[finalIndex & capacityBitMask];
        if (FCL_HASH_SET_EQUALITY_FUNC(elem, key))
        {
            break;
        }
    }
    finalIndex &= capacityBitMask;

    FCL_memcpy(&hashset->elements[finalIndex], key, sizeof(FCL_HASH_SET_KEY_TYPE));

    bool isOccupied = false;
    status = FCL_bitvector_get(hashset->allocated, finalIndex, &isOccupied);
    if (!isOccupied)
    {
        status = FCL_bitvector_set(hashset->allocated, finalIndex, true);
        hashset->size++;
    }

    if (status != FCL_OK) { return status; }
    
    if (hashset->size * FCL_HASH_SET_LOAD_FACTOR > hashset->capacity)
    {
        status = FCL_HASH_SET_RESIZE(hashset);
    }

    return status;
}

#define FCL_HASH_SET_GET FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_get)
static inline FCL_Error FCL_HASH_SET_GET(FCL_HASH_SET *hashset, const FCL_HASH_SET_KEY_TYPE *key, FCL_HASH_SET_KEY_TYPE **out)
{
    if (key == NULL)
    {
        *out = NULL;
        return FCL_ERROR_INVALID_ARGUMENT;
    }

    size_t placeIndex = FCL_HASH_SET_HASH(hashset, key);
    FCL_Error status = FCL_OK;
    uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashset->capacity));

    size_t finalIndex = placeIndex; 
    bool isOccupied = true;
    FCL_bitvector_get(hashset->allocated, finalIndex & capacityBitMask, &isOccupied);
    if (status != FCL_OK)
    {
        return status;
    }
    while (isOccupied)
    {
        FCL_HASH_SET_KEY_TYPE *elem = &hashset->elements[finalIndex & capacityBitMask];
        if (FCL_HASH_SET_EQUALITY_FUNC(elem, key))
        {
            *out = elem;
            return FCL_OK;
        }
        finalIndex++;
        status = FCL_bitvector_get(hashset->allocated, finalIndex & capacityBitMask, &isOccupied);
        if (status != FCL_OK)
        {
            return status;
        }
    }

    return FCL_ERROR_NOT_FOUND;
}

#define FCL_HASH_SET_REMOVE FCL_NAME_GEN(FCL, FCL_HASH_SET_KEY_TYPE, hashset_remove)
static inline FCL_Error FCL_HASH_SET_REMOVE(FCL_HASH_SET *hashset, const FCL_HASH_SET_KEY_TYPE *key)
{
    FCL_Error status = FCL_OK;
    FCL_HASH_SET_KEY_TYPE *node = NULL;
    const uint64_t capacityBitMask = FCL_BIT_MASK_64(FCL_ctz(hashset->capacity));
    size_t freeIndexPrev = SIZE_MAX;
    size_t freeIndexNext = SIZE_MAX;

    status = FCL_HASH_SET_GET(hashset, key, &node);
    if (status != FCL_OK)
    {
        return status;
    }
    size_t removeNodeIndex = ((uintptr_t)node - (uintptr_t)hashset->elements) / sizeof(FCL_HASH_SET_KEY_TYPE);

    status = FCL_HASH_SET_GET_FREE_IDX_PREV(hashset, removeNodeIndex, &freeIndexPrev);
    if (status != FCL_OK)
    {
        return status;
    }

    status = FCL_HASH_SET_GET_FREE_IDX(hashset, removeNodeIndex, &freeIndexNext);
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
            size_t keyIndex = FCL_HASH_SET_HASH(hashset, &hashset->elements[actualIdx]);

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
            FCL_memcpy( &hashset->elements[emptyNodeIndex & capacityBitMask],
                        &hashset->elements[candidateReplacementIndex & capacityBitMask],
                        sizeof(FCL_HASH_SET_KEY_TYPE));
            emptyNodeIndex = candidateReplacementIndex;
            maxReplacementIndex = candidateReplacementIndex & capacityBitMask;
        }

    } while(candidateReplacementIndex != SIZE_MAX);

    FCL_bitvector_set(hashset->allocated, emptyNodeIndex & capacityBitMask, false);
    hashset->size--;

    return status;
}


static inline FCL_Error FCL_HASH_SET_RESIZE(FCL_HASH_SET *hashset)
{
    size_t newCapacity = hashset->capacity << 1;

    uint64_t setIndex = 0;

    FCL_HASH_SET newHashSet = {};
    FCL_Error status = FCL_HASH_SET_INIT(hashset->allocator, &newHashSet, newCapacity);
    if (status != FCL_OK)
    {
        return status;
    }

    while (FCL_bitvector_get_next_set(hashset->allocated, setIndex, &setIndex) == FCL_OK)
    {
        FCL_HASH_SET_KEY_TYPE *elem = &hashset->elements[setIndex];
        FCL_HASH_SET_PUT(&newHashSet, elem);
        setIndex++;
    }

    FCL_HASH_SET_DESTROY(hashset);
    FCL_memcpy(hashset, &newHashSet, sizeof(FCL_HASH_SET));

    return FCL_OK;
}


#undef FCL_HASH_SET_ITERATOR
#undef FCL_HASH_SET

#undef FCL_HASH_SET_IT_BEGIN
#undef FCL_HASH_SET_IT_END
#undef FCL_HASH_SET_IT_NEXT
#undef FCL_HASH_SET_IT_EQUAL
#undef FCL_HASH_SET_IT_GET

#undef FCL_HASH_SET_HASH
#undef FCL_HASH_SET_INIT
#undef FCL_HASH_SET_DESTROY
#undef FCL_HASH_SET_GET_FREE_IDX
#undef FCL_HASH_SET_GET_FREE_IDX_PREV
#undef FCL_HASH_SET_RESIZE
#undef FCL_HASH_SET_PUT
#undef FCL_HASH_SET_GET
#undef FCL_HASH_SET_REMOVE

#undef FCL_HASH_SET_KEY_TYPE
#undef FCL_HASH_SET_VALUE_TYPE
#undef FCL_HASH_SET_HASH_FUNC
#undef FCL_HASH_SET_EQUALITY_FUNC

#undef FCL_HASH_SET_LOAD_FACTOR