#pragma once
#include "FCL_macros.h"

typedef enum
{
    FCL_OK,
    FCL_ERROR_OUT_OF_BOUNDS,
    FCL_ERROR_NULLPTR,
    FCL_ERROR_INVALID_STATE,
    FCL_ERROR_INVALID_ARGUMENT,
    FCL_ERROR_NOT_FOUND,
    FCL_ERROR_GENERIC,
    FCL_ERROR_ALLOC_FAILED,
    FCL_ERROR_INVALID_OPERATION,
    FCL_ERROR_INSUFFICIENT_RESOURCES,
    FCL_ERROR_NOT_SUPPORTED,
    FCL_ERROR_MAX,
} FCL_Error;

[[maybe_unused]] static const char *FCL_ErrorToStringArray[FCL_ERROR_MAX] = {
    [FCL_OK]                            = "FCL_OK",
    [FCL_ERROR_OUT_OF_BOUNDS]           = "FCL_ERROR_OUT_OF_BOUNDS",
    [FCL_ERROR_NULLPTR]                 = "FCL_ERROR_NULLPTR",
    [FCL_ERROR_INVALID_STATE]           = "FCL_ERROR_INVALID_STATE",
    [FCL_ERROR_INVALID_ARGUMENT]        = "FCL_ERROR_INVALID_ARGUMENT",
    [FCL_ERROR_NOT_FOUND]               = "FCL_ERROR_NOT_FOUND",
    [FCL_ERROR_GENERIC]                 = "FCL_ERROR_GENERIC",
    [FCL_ERROR_ALLOC_FAILED]            = "FCL_ERROR_ALLOC_FAILED",
    [FCL_ERROR_INVALID_OPERATION]       = "FCL_ERROR_INVALID_OPERATION",
    [FCL_ERROR_INSUFFICIENT_RESOURCES]  = "FCL_ERROR_INSUFFICIENT_RESOURCES",
    [FCL_ERROR_NOT_SUPPORTED]           = "FCL_ERROR_NOT_SUPPORTED",
};

void FCL_assert(const char *file, int line, const char *func, const char *condition, FCL_Error errorCode);
#define FCL_ASSERT(cond, errorCode) if (!(cond)) { FCL_assert(__FILE__, __LINE__, __func__, FCL_STRINGIFY(cond), errorCode); }
