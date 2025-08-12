#pragma once

#include "FCL_bit.h"
#include "FCL_error.h"
#include "FCL_macros.h"
#include "FCL_memory.h"
#include "limits.h"

typedef struct FCL_BitVector
{
    FCL_Allocator *allocator;
    size_t capacity;
    uint64_t *bits;
} FCL_BitVector;

static inline FCL_Error FCL_bitvector_init_intrusive(FCL_Allocator *allocator, FCL_BitVector *bitVector, uint64_t *arr, size_t capacity)
{
    FCL_ASSERT(allocator == NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(bitVector, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(arr, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(capacity > 0, FCL_ERROR_INVALID_ARGUMENT);

    bitVector->allocator = allocator;
    bitVector->capacity = capacity;
    bitVector->bits = arr;

    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_destroy_intrusive(FCL_BitVector *bitvector)
{
    if (bitvector->bits == NULL)
    {
        return FCL_OK;
    }

    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_memset(bitvector, 0, sizeof(*bitvector));
    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_init(FCL_Allocator *allocator, FCL_BitVector *bitVector, size_t capacity)
{
    FCL_ASSERT(allocator, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(bitVector, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(capacity > 0, FCL_ERROR_INVALID_ARGUMENT);

    size_t count = (capacity + (FCL_NUM_BITS(uint64_t)) - 1) / (FCL_NUM_BITS(uint64_t));

    uint64_t *bits = (uint64_t *)allocator->FCL_allocator_malloc(allocator->context, (sizeof(uint64_t) * count));
    if (bits == NULL)
    {
        return FCL_ERROR_ALLOC_FAILED;
    }

    FCL_memset(bits, 0ULL, sizeof(uint64_t) * count);
    bitVector->allocator = allocator;
    bitVector->capacity = capacity;
    bitVector->bits = bits;

    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_destroy(FCL_BitVector *bitvector)
{
    if (bitvector->bits == NULL)
    {
        return FCL_OK;
    }

    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(bitvector->allocator != NULL, FCL_ERROR_INVALID_ARGUMENT);


    FCL_Allocator *alloc = bitvector->allocator;
    alloc->FCL_allocator_free(alloc->context, bitvector->bits);

    FCL_memset(bitvector, 0, sizeof(*bitvector));
    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_get(FCL_BitVector *bitvector, size_t index, bool *val)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(index < bitvector->capacity, FCL_ERROR_INVALID_ARGUMENT);

    size_t elemIdx = index / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = index % FCL_NUM_BITS(uint64_t);

    *val = bitvector->bits[elemIdx] & FCL_BIT_SET(bitIdx);

    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_set(FCL_BitVector *bitvector, size_t index, bool val)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(index < bitvector->capacity, FCL_ERROR_INVALID_ARGUMENT);

    size_t elemIdx = index / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = index % FCL_NUM_BITS(uint64_t);

    if (val == true)
    {
        bitvector->bits[elemIdx] |= FCL_BIT_SET(bitIdx);
    }
    else
    {
        bitvector->bits[elemIdx] &= ~FCL_BIT_SET(bitIdx);
    }

    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_set_range(FCL_BitVector *bitvector, size_t index, size_t count, bool val)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(index + count <= bitvector->capacity, FCL_ERROR_INVALID_ARGUMENT);
    if (count == 0) { return FCL_OK; }

    size_t preAlignElemIdx = index / FCL_NUM_BITS(uint64_t);
    size_t preAlignBitIdx = index % FCL_NUM_BITS(uint64_t);
    size_t preAlignBitCount = FCL_MIN(FCL_NUM_BITS(uint64_t) - preAlignBitIdx, count);
    uint64_t preAlignMask = FCL_BIT_MASK_64(preAlignBitCount) << preAlignBitIdx;

    count -= preAlignBitCount;

    size_t wholeElemIdx = (index + preAlignBitCount) / FCL_NUM_BITS(uint64_t);
    size_t wholeElemCount = count / FCL_NUM_BITS(uint64_t);
    size_t wholeElemBitCount = wholeElemCount * FCL_NUM_BITS(uint64_t);

    count -= wholeElemBitCount;

    size_t postAlignElemIdx = wholeElemIdx + wholeElemCount;
    size_t postAlignBitCount = count % FCL_NUM_BITS(uint64_t);
    uint64_t postAlignMask = FCL_BIT_MASK_64(postAlignBitCount);

    count -= postAlignBitCount;

    FCL_ASSERT(count == 0, FCL_ERROR_INVALID_STATE);

    if (val == true)
    {
        bitvector->bits[preAlignElemIdx] |= preAlignMask;
        bitvector->bits[postAlignElemIdx] |= postAlignMask;
        FCL_memset(&bitvector->bits[wholeElemIdx], (char)UINT8_MAX, sizeof(uint64_t) * wholeElemCount);
    }
    else
    {
        bitvector->bits[preAlignElemIdx] &= ~preAlignMask;
        bitvector->bits[postAlignElemIdx] &= ~postAlignMask;
        FCL_memset(&bitvector->bits[wholeElemIdx], 0, sizeof(uint64_t) * wholeElemCount);
    }

    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_get_next_set(FCL_BitVector *bitvector, size_t startIndex, size_t *outIndex)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    if (startIndex == bitvector->capacity) { return FCL_ERROR_NOT_FOUND; }


    size_t elemIdx = startIndex / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = startIndex % FCL_NUM_BITS(uint64_t);

    size_t setIdx = SIZE_MAX;

    uint64_t startMask = ~FCL_BIT_MASK_64(bitIdx);
    uint64_t remainderMask = bitvector->bits[elemIdx] & startMask;
    uint64_t wholeElems = FCL_ROUND_UP(bitvector->capacity, FCL_NUM_BITS(uint64_t)) / FCL_NUM_BITS(uint64_t);

    if (remainderMask != 0)
    {
        setIdx = (elemIdx * FCL_NUM_BITS(uint64_t)) + FCL_ctz(remainderMask);
        goto check_capacity;
    }
    for (size_t i = elemIdx + 1; i < wholeElems; i++)
    {
        if (bitvector->bits[i] != 0)
        {
            setIdx = (i * FCL_NUM_BITS(uint64_t)) + FCL_ctz(bitvector->bits[i]);
            goto check_capacity;
        }
    }

check_capacity:
    if (setIdx >= bitvector->capacity) { return FCL_ERROR_NOT_FOUND; }

    *outIndex = setIdx;
    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_get_next_cleared(FCL_BitVector *bitvector, size_t startIndex, size_t *outIndex)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    if (startIndex == bitvector->capacity) { return FCL_ERROR_NOT_FOUND; }

    size_t elemIdx = startIndex / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = startIndex % FCL_NUM_BITS(uint64_t);

    size_t clearedIdx = SIZE_MAX;

    uint64_t startMask = FCL_BIT_MASK_64(bitIdx);
    uint64_t remainderMask = bitvector->bits[elemIdx] | startMask;
    uint64_t wholeElems = FCL_ROUND_UP(bitvector->capacity, FCL_NUM_BITS(uint64_t)) / FCL_NUM_BITS(uint64_t);

    if (remainderMask != UINT64_MAX)
    {
        clearedIdx = (elemIdx * FCL_NUM_BITS(uint64_t)) + FCL_ctz(~remainderMask);
        goto check_capacity;
    }
    for (size_t i = elemIdx + 1; i < wholeElems; i++)
    {
        if (bitvector->bits[i] != UINT64_MAX)
        {
            clearedIdx = (i * FCL_NUM_BITS(uint64_t)) + FCL_ctz(~bitvector->bits[i]);
            goto check_capacity;
        }
    }

check_capacity:
    if (clearedIdx >= bitvector->capacity) { return FCL_ERROR_NOT_FOUND; }

    *outIndex = clearedIdx;
    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_get_prev_set(FCL_BitVector *bitvector, size_t endIndex, size_t *outIndex)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(endIndex <= bitvector->capacity, FCL_ERROR_INVALID_ARGUMENT);

    if (endIndex == 0)
    {
        return FCL_ERROR_NOT_FOUND;
    }

    size_t elemIdx = endIndex / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = endIndex % FCL_NUM_BITS(uint64_t);

    size_t setIdx = SIZE_MAX;

    uint64_t startMask = FCL_BIT_MASK_64(bitIdx);
    uint64_t remainderMask = bitvector->bits[elemIdx] & startMask;

    if (remainderMask != 0)
    {
        setIdx = (elemIdx * FCL_NUM_BITS(uint64_t)) + FCL_NUM_BITS(uint64_t) - FCL_clz(remainderMask) - 1;
        goto done;
    }
    for (size_t i = 1; i <= elemIdx; i++)
    {
        size_t idx = elemIdx - i;
        if (bitvector->bits[idx] != 0)
        {
            setIdx = (idx * FCL_NUM_BITS(uint64_t)) + FCL_NUM_BITS(uint64_t) - FCL_clz(bitvector->bits[idx]) - 1;
            goto done;
        }
    }

done:
    if (setIdx == SIZE_MAX) { return FCL_ERROR_NOT_FOUND; }

    *outIndex = setIdx;
    return FCL_OK;
}

static inline FCL_Error FCL_bitvector_get_prev_cleared(FCL_BitVector *bitvector, size_t endIndex, size_t *outIndex)
{
    FCL_ASSERT(bitvector != NULL, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(endIndex <= bitvector->capacity, FCL_ERROR_INVALID_ARGUMENT);

    if (endIndex == 0)
    {
        return FCL_ERROR_NOT_FOUND;
    }

    size_t elemIdx = endIndex / FCL_NUM_BITS(uint64_t);
    size_t bitIdx  = endIndex % FCL_NUM_BITS(uint64_t);

    size_t clearedIdx = SIZE_MAX;

    uint64_t startMask = FCL_BIT_MASK_64(bitIdx);
    uint64_t remainderMask = ~bitvector->bits[elemIdx] & startMask;

    if (remainderMask != 0)
    {
        clearedIdx = (elemIdx * FCL_NUM_BITS(uint64_t)) + FCL_NUM_BITS(uint64_t) - FCL_clz(remainderMask) - 1;
        goto done;
    }
    if (elemIdx == 0)
    {
        return FCL_ERROR_NOT_FOUND;
    }

    for (size_t i = 1; i <= elemIdx; i++)
    {
        size_t idx = elemIdx - i;
        if (bitvector->bits[idx] != UINT64_MAX)
        {
            clearedIdx = (idx * FCL_NUM_BITS(uint64_t)) + FCL_NUM_BITS(uint64_t) - FCL_clz(~bitvector->bits[idx]) - 1;
            goto done;
        }
    }

done:
    if (clearedIdx == SIZE_MAX) { return FCL_ERROR_NOT_FOUND; }
    *outIndex = clearedIdx;
    return FCL_OK;
}