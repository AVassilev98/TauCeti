#pragma once

#include "stdint.h"
#include "stdbool.h"

static inline uint64_t FCL_knuth_hash(uint64_t key)
{
    static const uint64_t KNUTH_MULT = 11400714819323198485ull;
    return key * KNUTH_MULT;
}

static inline bool FCL_eq_func_uint64(uint64_t valA, uint64_t valB)
{
    return valA == valB;
}
static inline bool FCL_eq_func_ptr(void *valA, void *valB)
{
    return valA == valB;
}