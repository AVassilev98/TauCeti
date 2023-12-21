#pragma once
#include "stdint.h"

#define STRINGIFY(s) #s
#define FIELD_BASE(field) ((0ULL?field))
#define FIELD_EXTENT(field) ((1ULL?field))
#define FIELD_SHIFT_B(field) (FIELD_BASE(field) % 64ULL)
#define FIELD_SHIFT_E(field) (FIELD_EXTENT(field) % 64ULL)
#define FIELD_MASK(field) ((UINT64_MAX ^ (UINT64_MAX << FIELD_SHIFT_E(field))) >> (FIELD_SHIFT_B(field)))
#define FIELD_SHIFTMASK(field) (FIELD_MASK(field) << FIELD_SHIFT_B(field))

#define FIELD_SET_V(out, reg, field, val) (out = ((out &~FIELD_SHIFTMASK(reg##field)) | (((uint64_t)val << FIELD_SHIFT_B(reg##field)) & FIELD_SHIFTMASK(reg##field))))
#define FIELD_SET_C(out, reg, field, const) (out = ((out &~FIELD_SHIFTMASK(reg##field)) | (((uint64_t)reg##field##const << FIELD_SHIFT_B(reg##field)) & FIELD_SHIFTMASK(reg##field))))
#define FIELD_GET(out, reg, field, const) (out = ((out &~FIELD_SHIFTMASK(reg##field)) | (((uint64_t)reg##field##const << FIELD_SHIFT_B(reg##field)) & FIELD_SHIFTMASK(reg##field))))

#define GET_CSR_REG(reg, value)                 \
        asm volatile("csrr %0, "STRINGIFY(reg)  \
        : "=r" (value))

#define SET_CSR_REG(reg, value)                 \
    asm volatile("csrw " STRINGIFY(reg) ", %0"  \
        :                                       \
        : "r"(value))

