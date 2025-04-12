#pragma once
#include "stdint.h"

#define STRINGIFY(s) #s
#define FIELD_BASE(field) ((0ULL?field))
#define FIELD_EXTENT(field) ((1ULL?field))
#define FIELD_SHIFT_B(field) (FIELD_BASE(field) % 64ULL)
#define FIELD_SHIFT_E(field) (FIELD_EXTENT(field) % 64ULL)
#define FIELD_MASK(field) (UINT64_MAX >> (63 - FIELD_SHIFT_E(field) + FIELD_SHIFT_B(field)))
#define FIELD_SHIFTMASK(field) (FIELD_MASK(field) << FIELD_SHIFT_B(field))
#define FIELD_SIZE(field) (FIELD_EXTENT(field) - FIELD_BASE(field) + 1ULL)

#define FIELD_SET_V(out, reg, field, val) (out = ((out & (~FIELD_SHIFTMASK(reg##field))) | (((uint64_t)val << FIELD_SHIFT_B(reg##field)) & FIELD_SHIFTMASK(reg##field))))
#define FIELD_SET_C(out, reg, field, const) (out = ((out & (~FIELD_SHIFTMASK(reg##field))) | (((uint64_t)reg##field##const << FIELD_SHIFT_B(reg##field)) & FIELD_SHIFTMASK(reg##field))))
#define FIELD_GET(regval, reg, field) ((regval >> FIELD_SHIFT_B(reg##field)) & FIELD_MASK(reg##field))

#define BIT_SET(bit) (1UL << bit)
#define BIT_SET_64(bit) (1ULL << bit)

#define GET_CSR_REG(reg, value)                 \
        asm volatile("csrr %0, "STRINGIFY(reg)  \
        : "=r" (value))

#define SET_CSR_REG(reg, value)                 \
    asm volatile("csrw " STRINGIFY(reg) ", %0"  \
        :                                       \
        : "r"(value))

#define MEMBAR() asm volatile("fence w, w")