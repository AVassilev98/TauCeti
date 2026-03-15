#pragma once

#include "FCL_memory.h"
#include "stddef.h"
#include "FCL_error.h"
#include "FCL_allocator.h"
#include "stdbool.h"

typedef struct FCL_String FCL_String;
typedef struct FCL_StringView FCL_StringView;

static inline FCL_String *FCL_String_allocate(FCL_Allocator *allocator, size_t capacity);
static inline FCL_String *FCL_String_create(FCL_Allocator *allocator, size_t capacity);
static inline void        FCL_String_destroy(FCL_String *string);
static inline FCL_String *FCL_String_copy(FCL_Allocator *allocator, const FCL_String *str);
static inline FCL_String *FCL_String_copy_cstr(FCL_Allocator *allocator, const char *str, size_t capacity);

static inline FCL_String *FCL_String_concat(FCL_Allocator *allocator, FCL_String **strs, size_t numStrs, size_t capacity);
static inline FCL_Error   FCL_String_concat_inline(FCL_String *base, FCL_String **strs, size_t numStrs);
static inline FCL_String *FCL_String_concat_cstr(FCL_Allocator *allocator, const char **strs, size_t numStrs, size_t capacity);
static inline FCL_Error   FCL_String_concat_cstr_inline(FCL_String *base, const char **strs, size_t numStrs);
static inline FCL_String *FCL_String_concat_view(FCL_Allocator *allocator, const FCL_StringView **strs, size_t numStrs, size_t capacity);
static inline FCL_Error   FCL_String_concat_view_inline(FCL_String *base, const FCL_StringView **strs, size_t numStrs);
static inline FCL_Error   FCL_String_append(FCL_String *base, char c);

static inline char   FCL_String_at(FCL_String *str, size_t idx);
static inline size_t FCL_String_len(const FCL_String *str);
static inline size_t FCL_strlen(const char *a);
static inline size_t FCL_String_capacity(const FCL_String *str);
static inline const char *FCL_String_cstr(const FCL_String *str);
static inline bool FCL_String_eql(const FCL_String *a, const FCL_String *b);

static inline size_t FCL_String_find(FCL_String *str, size_t startIdx, size_t endIdx, char c);
static inline size_t FCL_String_find_all(FCL_String *str, size_t startIdx, size_t endIdx, char c, size_t *out, size_t count);
static inline size_t FCL_String_find_last(FCL_String *str, size_t startIdx, size_t endIdx, char c);

static inline FCL_Error FCL_StringView_from_string(FCL_StringView *out, FCL_String *base, size_t startIdx, size_t len);
static inline FCL_Error FCL_StringView_from_cstr(FCL_StringView *out, const char *base, size_t startIdx, size_t len);
static inline bool FCL_StringView_eql(const FCL_StringView *a, const FCL_StringView *b);
static inline bool FCL_StringView_string_eql(const FCL_StringView *a, const FCL_String *b);
static inline size_t FCL_StringView_find(FCL_StringView *a, size_t startIdx, size_t endIdx, char c);
static inline size_t FCL_StringView_find_all(FCL_StringView *a, size_t startIdx, size_t endIdx, char c, size_t *out, size_t count);
static inline size_t FCL_StringView_find_last(FCL_StringView *a, size_t startIdx, size_t endIdx, char c);

static inline uint64_t FCL_String_hash(FCL_String *string);
static inline uint64_t FCL_StringView_hash(FCL_StringView *string);
static inline uint64_t FCL_cstr_hash(const char *string);

struct FCL_String
{
    FCL_Allocator *allocator;
    size_t len;
    size_t capacity;
    char data[];
};

struct FCL_StringView
{
    const char *data;
    size_t len;
};

#define FCL_STRING_VIEW(str) ((FCL_StringView){ .data = (str), .len = sizeof(str) - 1 })

static inline FCL_String *FCL_String_allocate(FCL_Allocator *allocator, size_t capacity)
{
    FCL_String *ret = (FCL_String *)FCL_allocator_malloc(allocator, sizeof(FCL_String) + capacity + 1UL);
    return ret;
}

static inline FCL_String *FCL_String_create(FCL_Allocator *allocator, size_t capacity)
{
    FCL_String *ret = FCL_String_allocate(allocator, capacity);
    if (ret == NULL) { return NULL; }
    ret->capacity = capacity;
    ret->len = 0;
    FCL_memset(ret->data, '\0', ret->capacity + 1);
    return ret;
}

static inline void FCL_String_destroy(FCL_String *string)
{
    FCL_allocator_free(string->allocator, string);
}

static inline FCL_String *FCL_String_copy(FCL_Allocator *allocator, const FCL_String *str)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);

    FCL_String *ret = FCL_String_allocate(allocator, str->capacity);
    if (ret == NULL) { return NULL; }
    FCL_memcpy(ret, str, sizeof(FCL_String) + str->capacity + 1UL);
    return ret;
}

static inline FCL_String *FCL_String_copy_cstr(FCL_Allocator *allocator, const char *str, size_t capacity)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);
    const size_t len = FCL_strlen(str);
    if (len > capacity) { return NULL; }
    FCL_String *ret = FCL_String_allocate(allocator, capacity);
    if (ret == NULL) { return NULL; }

    ret->capacity = capacity;
    ret->len = len;
    ret->allocator = allocator;
    FCL_memcpy(ret->data, str, len);
    return ret;
}

static inline FCL_String *FCL_String_concat(FCL_Allocator *allocator, FCL_String **strs, size_t numStrs, size_t capacity)
{
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    FCL_String *ret = FCL_String_create(allocator, capacity);
    if (ret == NULL) { return NULL; }
    FCL_Error status = FCL_String_concat_inline(ret, strs, numStrs);
    if (status != FCL_OK)
    {
        FCL_allocator_free(allocator, ret);
        return NULL;
    }
    return ret;
}

static inline FCL_Error FCL_String_concat_inline(FCL_String *base, FCL_String **strs, size_t numStrs)
{
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    size_t newSize = base->len;

    for (size_t i = 0; i < numStrs; i++)
    {
        if (newSize + strs[i]->len > base->capacity)
        {
            return FCL_ERROR_INSUFFICIENT_RESOURCES;
        }
        FCL_memcpy(base->data + newSize, strs[i]->data, strs[i]->len);
        newSize += strs[i]->len;
    }
    base->len = newSize;
    return FCL_OK;
}

static inline FCL_String *FCL_String_concat_cstr(FCL_Allocator *allocator, const char **strs, size_t numStrs, size_t capacity)
{
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    FCL_String *ret = FCL_String_create(allocator, capacity);
    if (ret == NULL) { return NULL; }
    FCL_Error status = FCL_String_concat_cstr_inline(ret, strs, numStrs);
    if (status != FCL_OK)
    {
        FCL_allocator_free(allocator, ret);
        return NULL;
    }
    return ret;
}
static inline FCL_Error FCL_String_concat_cstr_inline(FCL_String *base, const char **strs, size_t numStrs)
{
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    size_t newSize = base->len;

    for (size_t i = 0; i < numStrs; i++)
    {
        size_t strLen = FCL_strlen(strs[i]);
        if (newSize + strLen > base->capacity)
        {
            return FCL_ERROR_INSUFFICIENT_RESOURCES;
        }
        FCL_memcpy(base->data + newSize, strs[i], strLen);
        newSize += strLen;
    }
    base->len = newSize;
    return FCL_OK;
}

static inline FCL_String *FCL_String_concat_view(FCL_Allocator *allocator, const FCL_StringView **strs, size_t numStrs, size_t capacity)
{
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    FCL_String *ret = FCL_String_create(allocator, capacity);
    if (ret == NULL) { return NULL; }
    FCL_Error status = FCL_String_concat_view_inline(ret, strs, numStrs);
    if (status != FCL_OK)
    {
        FCL_allocator_free(allocator, ret);
        return NULL;
    }
    return ret;
}

static inline FCL_Error FCL_String_concat_view_inline(FCL_String *base, const FCL_StringView **strs, size_t numStrs)
{
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);
    FCL_ASSERT(strs, FCL_ERROR_NULLPTR);
    FCL_ASSERT(numStrs > 0, FCL_ERROR_INVALID_ARGUMENT);

    size_t newSize = base->len;

    for (size_t i = 0; i < numStrs; i++)
    {
        if (newSize + strs[i]->len > base->capacity)
        {
            return FCL_ERROR_INSUFFICIENT_RESOURCES;
        }
        FCL_memcpy(base->data + newSize, strs[i]->data, strs[i]->len);
        newSize += strs[i]->len;
    }
    base->len = newSize;
    return FCL_OK;
}

static inline FCL_Error FCL_String_append(FCL_String *base, char c)
{
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);
    if (c == '\0') { return FCL_OK; }
    if (base->len == base->capacity) { return FCL_ERROR_INSUFFICIENT_RESOURCES; }
    base->data[base->len] = c;
    base->len++;
    return FCL_OK;
}

static inline char FCL_String_at(FCL_String *str, size_t idx)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);
    FCL_ASSERT(idx < str->len, FCL_ERROR_INVALID_ARGUMENT);
    return str->data[idx];
}

static inline size_t FCL_String_len(const FCL_String *str)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);
    return str->len;
}

static inline size_t FCL_String_capacity(const FCL_String *str)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);
    return str->capacity;
}

static inline const char *FCL_String_cstr(const FCL_String *str)
{
    FCL_ASSERT(str, FCL_ERROR_NULLPTR);
    return str->data;
}

static inline bool FCL_String_eql(const FCL_String *a, const FCL_String *b)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(b, FCL_ERROR_NULLPTR);

    if (a == b)           { return true; }
    if (a->len != b->len) { return false; }
    return FCL_memcmp(a->data, b->data, a->len);
}

static inline size_t FCL_strlen(const char *a)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    size_t len = 0;
    while (*a != '\0') { len++; a++; }
    return len;
}

static inline size_t FCL_String_find(FCL_String *str, size_t startIdx, size_t endIdx, char c)
{
    FCL_StringView view = {};
    FCL_Error status = FCL_StringView_from_string(&view, str, 0, str->len);
    if (status != FCL_OK) { return SIZE_MAX; }

    return FCL_StringView_find(&view, startIdx, endIdx, c);
}

static inline size_t FCL_String_find_all(FCL_String *str, size_t startIdx, size_t endIdx, char c, size_t *out, size_t count)
{
    FCL_StringView view = {};
    FCL_Error status = FCL_StringView_from_string(&view, str, 0, str->len);
    if (status != FCL_OK) { return SIZE_MAX; }

    return FCL_StringView_find_all(&view, startIdx, endIdx, c, out, count);
}

static inline size_t FCL_String_find_last(FCL_String *str, size_t startIdx, size_t endIdx, char c)
{
    FCL_StringView view = {};
    FCL_Error status = FCL_StringView_from_string(&view, str, 0, str->len);
    if (status != FCL_OK) { return SIZE_MAX; }

    return FCL_StringView_find_last(&view, startIdx, endIdx, c);
}

static inline FCL_Error FCL_StringView_from_string(FCL_StringView *out, FCL_String *base, size_t startIdx, size_t len)
{
    FCL_ASSERT(out, FCL_ERROR_NULLPTR);
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);
    FCL_ASSERT(startIdx + len <= base->len, FCL_ERROR_INVALID_ARGUMENT);

    out->data = &base->data[startIdx];
    out->len = len;
    return FCL_OK;
}

static inline FCL_Error FCL_StringView_from_cstr(FCL_StringView *out, const char *base, size_t startIdx, size_t len)
{
    FCL_ASSERT(out, FCL_ERROR_NULLPTR);
    FCL_ASSERT(base, FCL_ERROR_NULLPTR);

    size_t strLen = FCL_strlen(base);
    if (startIdx + len > strLen) { return FCL_ERROR_INVALID_ARGUMENT; }

    out->data = &base[startIdx];
    out->len = len;

    return FCL_OK;
}

static inline bool FCL_StringView_eql(const FCL_StringView *a, const FCL_StringView *b)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(b, FCL_ERROR_NULLPTR);
    if (a->len != b->len) { return false; }
    if (a->data == b->data) { return true; }
    return FCL_memcmp(a->data, b->data, a->len);
}

static inline bool FCL_StringView_string_eql(const FCL_StringView *a, const FCL_String *b)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(b, FCL_ERROR_NULLPTR);
    if (a->data == b->data) { return true; }
    if (a->len != b->len) { return false; }
    return FCL_memcmp(a->data, b->data, a->len);
}

static inline size_t FCL_StringView_find(FCL_StringView *a, size_t startIdx, size_t endIdx, char c)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(startIdx < a->len, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(endIdx >= startIdx, FCL_ERROR_INVALID_ARGUMENT);

    for (size_t i = startIdx; i < endIdx; i++)
    {
        if (a->data[i] == c)
        {
            return i;
        }
    }

    return SIZE_MAX;
}

static inline size_t FCL_StringView_find_all(FCL_StringView *a, size_t startIdx, size_t endIdx, char c, size_t *out, size_t count)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(startIdx < a->len, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(endIdx >= startIdx, FCL_ERROR_INVALID_ARGUMENT);

    size_t numHits = 0;
    for (size_t i = startIdx; i < endIdx; i++)
    {
        if (a->data[i] == c)
        {
            if (numHits == count)
            {
                return FCL_ERROR_INSUFFICIENT_RESOURCES;
            }
            out[numHits] = i;
            numHits++;
        }
    }
    return numHits;
}

static inline size_t FCL_StringView_find_last(FCL_StringView *a, size_t startIdx, size_t endIdx, char c)
{
    FCL_ASSERT(a, FCL_ERROR_NULLPTR);
    FCL_ASSERT(startIdx < a->len, FCL_ERROR_INVALID_ARGUMENT);
    FCL_ASSERT(endIdx >= startIdx, FCL_ERROR_INVALID_ARGUMENT);

    size_t lastSeenIdx = SIZE_MAX;
    for (size_t i = startIdx; i < endIdx; i++)
    {
        if (a->data[i] == c)
        {
            lastSeenIdx = i;
        }
    }
    return lastSeenIdx;
}

static inline uint64_t FCL_cstr_hash(const char *string)
{
    uint64_t hash = 14695981039346656037ULL;

    while (*string != '\0')
    {
        size_t c = *string;
        hash = (hash ^ c) *1099511628211ULL;
        string++;
    }

    return hash;
}

static inline uint64_t FCL_String_hash(FCL_String *string)
{
    FCL_StringView sv = {.data = NULL, .len = 0};
    FCL_ASSERT(FCL_StringView_from_string(&sv, string, 0, string->len) == FCL_OK, FCL_ERROR_INVALID_STATE);
    return FCL_StringView_hash(&sv);
}

static inline uint64_t FCL_StringView_hash(FCL_StringView *string)
{
    uint64_t hash = 14695981039346656037ULL;

    for (size_t i = 0; i < string->len; i++)
    {
        size_t c = (unsigned char)string->data[i];
        hash = (hash ^ c) *1099511628211ULL;
    }

    return hash;
}
