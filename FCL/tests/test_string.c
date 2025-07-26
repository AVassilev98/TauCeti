#include "tests_common.h"
#include "FCL_allocator.h"
#include "FCL_error.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>   /* for memcmp in a few sanity checks */

#include "FCL_string.h"  /* the header you provided */

/* ---------- Helpers ---------- */

static FCL_String* make_s(const char* cstr, size_t cap) {
    return FCL_String_copy_cstr(&g_genericAllocator, cstr, cap);
}

static void free_s(FCL_String* s) {
    if (s) { FCL_allocator_free(&g_genericAllocator, s); }
}

static void expect_bytes_eq(const char* a, const char* b, size_t n) {
    FCL_ASSERT(memcmp(a, b, n) == 0, FCL_ERROR_GENERIC);
}

/* ---------- Tests ---------- */

static void test_create_basic() {
    FCL_String* s = FCL_String_create(&g_genericAllocator, 16);
    FCL_ASSERT(s != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(s) == 0, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_capacity(s) == 16, FCL_ERROR_GENERIC);
    /* After create, data must be zeroed (cstr[0] == '\0') */
    FCL_ASSERT(FCL_String_cstr(s)[0] == '\0', FCL_ERROR_GENERIC);
    free_s(s);
    printf("test_create_basic passed.\n");
}

static void test_copy_cstr_in_bounds() {
    const char* msg = "hello";
    FCL_String* s = FCL_String_copy_cstr(&g_genericAllocator, msg, 32);
    FCL_ASSERT(s != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(s) == 5, FCL_ERROR_GENERIC);
    expect_bytes_eq(FCL_String_cstr(s), msg, 5);
    FCL_ASSERT(FCL_String_cstr(s)[FCL_String_len(s)] == '\0', FCL_ERROR_GENERIC);
    free_s(s);
    printf("test_copy_cstr_in_bounds passed.\n");
}

static void test_copy_cstr_overflow_returns_null() {
    const char* msg = "hello world";
    FCL_String* s = FCL_String_copy_cstr(&g_genericAllocator, msg, 5 /* too small */);
    FCL_ASSERT(s == NULL, FCL_ERROR_GENERIC);
    printf("test_copy_cstr_overflow_returns_null passed.\n");
}

static void test_copy_roundtrip() {
    FCL_String* a = FCL_String_create(&g_genericAllocator, 16);
    FCL_ASSERT(a != NULL, FCL_ERROR_GENERIC);
    FCL_String_append(a, 'A');
    FCL_String_append(a, 'B');
    FCL_String_append(a, 'C');

    FCL_String* b = FCL_String_copy(&g_genericAllocator, a);
    FCL_ASSERT(b != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(b) == FCL_String_len(a), FCL_ERROR_GENERIC);
    expect_bytes_eq(FCL_String_cstr(b), FCL_String_cstr(a), FCL_String_len(a));

    free_s(a);
    free_s(b);
    printf("test_copy_roundtrip passed.\n");
}

static void test_append_with_capacity_and_nul_skip() {
    FCL_String* s = FCL_String_create(&g_genericAllocator, 3);
    FCL_ASSERT(s != NULL, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_String_append(s, 'x') == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_append(s, '\0') == FCL_OK, FCL_ERROR_GENERIC); /* no-op */
    FCL_ASSERT(FCL_String_append(s, 'y') == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_append(s, 'z') == FCL_OK, FCL_ERROR_GENERIC);
    /* Next should fail (at capacity) */
    FCL_ASSERT(FCL_String_append(s, '!') == FCL_ERROR_INSUFFICIENT_RESOURCES, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_String_len(s) == 3, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_at(s, 0) == 'x', FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_at(s, 1) == 'y', FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_at(s, 2) == 'z', FCL_ERROR_GENERIC);

    /* After appends, ensure trailing byte is 0 for cstr use — current impl *happens* to pass here
       because create zeroed the tail, but generally not guaranteed on concat/copy_cstr. */
    FCL_ASSERT(FCL_String_cstr(s)[FCL_String_len(s)] == '\0', FCL_ERROR_GENERIC);

    free_s(s);
    printf("test_append_with_capacity_and_nul_skip passed.\n");
}

static void test_concat_inline_with_strings() {
    FCL_String* base = FCL_String_create(&g_genericAllocator, 32);
    FCL_String* s1 = make_s("foo", 8);
    FCL_String* s2 = make_s("bar", 8);
    FCL_String* arr[2] = { s1, s2 };

    FCL_ASSERT(base && s1 && s2, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_concat_inline(base, arr, 2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(base) == 6, FCL_ERROR_GENERIC);
    expect_bytes_eq(FCL_String_cstr(base), "foobar", 6);
    FCL_ASSERT(FCL_String_cstr(base)[FCL_String_len(base)] == '\0', FCL_ERROR_GENERIC);

    free_s(s1); free_s(s2); free_s(base);
    printf("test_concat_inline_with_strings passed.\n");
}

static void test_concat_cstr_inline_and_errors() {
    FCL_String* base = FCL_String_create(&g_genericAllocator, 7);
    const char* parts_ok[2] = { "ab", "cdef" };  /* 2 + 4 = 6 <= 7 OK */
    const char* parts_bad[2] = { "abcdef", "gh" }; /* 6 + 2 = 8 > 7 -> error */

    FCL_ASSERT(base != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_concat_cstr_inline(base, parts_ok, 2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(base) == 6, FCL_ERROR_GENERIC);
    expect_bytes_eq(FCL_String_cstr(base), "abcdef", 6);

    /* Next concat should fail due to capacity */
    FCL_ASSERT(FCL_String_concat_cstr_inline(base, parts_bad, 2) == FCL_ERROR_INSUFFICIENT_RESOURCES, FCL_ERROR_GENERIC);

    FCL_ASSERT(FCL_String_cstr(base)[FCL_String_len(base)] == '\0', FCL_ERROR_GENERIC);

    free_s(base);
    printf("test_concat_cstr_inline_and_errors passed.\n");
}

static void test_concat_view_inline() {
    FCL_String* src = make_s("mango", 16);
    FCL_StringView v1, v2;
    FCL_ASSERT(FCL_StringView_from_string(&v1, src, 0, 2) == FCL_OK, FCL_ERROR_GENERIC); /* "ma" */
    FCL_ASSERT(FCL_StringView_from_string(&v2, src, 2, 3) == FCL_OK, FCL_ERROR_GENERIC); /* "ngo" */
    const FCL_StringView* views[2] = { &v1, &v2 };

    FCL_String* base = FCL_String_create(&g_genericAllocator, 16);
    FCL_ASSERT(FCL_String_concat_view_inline(base, views, 2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(base) == 5, FCL_ERROR_GENERIC);
    expect_bytes_eq(FCL_String_cstr(base), "mango", 5);
    FCL_ASSERT(FCL_String_cstr(base)[FCL_String_len(base)] == '\0', FCL_ERROR_GENERIC);

    free_s(src); free_s(base);
    printf("test_concat_view_inline passed.\n");
}

static void test_string_eql_semantics() {
    FCL_String* a = make_s("abc", 8);
    FCL_String* b = make_s("abc", 8);
    FCL_String* c = make_s("abd", 8);

    /* should be true for equal, false for different — current impl is inverted (memcmp result) */
    FCL_ASSERT(FCL_String_eql(a, b) == true, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_eql(a, c) == false, FCL_ERROR_GENERIC);

    free_s(a); free_s(b); free_s(c);
    printf("test_string_eql_semantics passed.\n");
}

static void test_find_and_find_last() {
    FCL_String* s = make_s("abracadabra", 32);
    size_t L = FCL_String_len(s);

    /* first 'a' */
    size_t i0 = FCL_String_find(s, 0, L, 'a');
    FCL_ASSERT(i0 == 0, FCL_ERROR_GENERIC);

    /* first 'a' after index 1 */
    size_t i1 = FCL_String_find(s, 1, L, 'a');
    FCL_ASSERT(i1 == 3, FCL_ERROR_GENERIC);

    /* last 'a' */
    size_t il = FCL_String_find_last(s, 0, L, 'a');
    FCL_ASSERT(il == 10, FCL_ERROR_GENERIC);

    /* no 'z' */
    size_t nf = FCL_String_find(s, 0, L, 'z');
    FCL_ASSERT(nf == SIZE_MAX, FCL_ERROR_GENERIC);

    free_s(s);
    printf("test_find_and_find_last passed.\n");
}

static void test_find_all_and_errors() {
    FCL_String* s = make_s("a_a_a_", 16);  /* positions of 'a' are 0,2,4 */
    size_t L = FCL_String_len(s);
    size_t idx[2] = { SIZE_MAX, SIZE_MAX };

    /* buffer too small: expect error code; function returns size_t but uses FCL_ERROR_INSUFFICIENT_RESOURCES */
    size_t rc = FCL_String_find_all(s, 0, L, 'a', idx, 2);
    FCL_ASSERT(rc == (size_t)FCL_ERROR_INSUFFICIENT_RESOURCES, FCL_ERROR_GENERIC);

    /* buffer large enough */
    size_t idx3[3] = {0};
    size_t n = FCL_String_find_all(s, 0, L, 'a', idx3, 3);
    FCL_ASSERT(n == 3, FCL_ERROR_GENERIC);
    FCL_ASSERT(idx3[0] == 0 && idx3[1] == 2 && idx3[2] == 4, FCL_ERROR_GENERIC);

    free_s(s);
    printf("test_find_all_and_errors passed.\n");
}

static void test_stringview_from_string_bounds() {
    FCL_String* s = make_s("hello", 16);
    FCL_StringView vOK;

    /* valid slice */
    FCL_ASSERT(FCL_StringView_from_string(&vOK, s, 1, 3) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(vOK.len == 3, FCL_ERROR_GENERIC);
    expect_bytes_eq(vOK.data, "ell", 3);

    free_s(s);
    printf("test_stringview_from_string_bounds passed.\n");
}

static void test_stringview_from_cstr_bounds_bug() {
    const char* base = "world";
    FCL_StringView vOK, vBad;

    FCL_ASSERT(FCL_StringView_from_cstr(&vOK, base, 1, 3) == FCL_OK, FCL_ERROR_GENERIC);  /* expect slice "orl" */

    /* invalid slice should error; current code may accept it */
    FCL_ASSERT(FCL_StringView_from_cstr(&vBad, base, 5, 1) == FCL_ERROR_INVALID_ARGUMENT, FCL_ERROR_GENERIC);

    printf("test_stringview_from_cstr_bounds_bug passed.\n");
}

static void test_stringview_eql_semantics() {
    FCL_String* s = make_s("kilo", 16);
    FCL_StringView v1, v2, v3;
    FCL_StringView_from_string(&v1, s, 0, 4);    /* "kilo" */
    FCL_StringView_from_string(&v2, s, 0, 4);    /* "kilo" */
    FCL_StringView_from_string(&v3, s, 0, 3);    /* "kil" */

    FCL_ASSERT(FCL_StringView_eql(&v1, &v2) == true, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_StringView_eql(&v1, &v3) == false, FCL_ERROR_GENERIC);

    /* against string */
    FCL_ASSERT(FCL_StringView_string_eql(&v1, s) == true, FCL_ERROR_GENERIC);

    free_s(s);
    printf("test_stringview_eql_semantics passed.\n");
}

static void test_cstr_after_concat_and_copycstr_needs_nul() {
    /* These should guarantee cstr[len] == 0 for safe interop with C APIs */
    FCL_String* a = make_s("AA", 8);
    FCL_String* b = make_s("BB", 8);
    FCL_String* arr[2] = { a, b };

    FCL_String* base = FCL_String_create(&g_genericAllocator, 8);
    FCL_ASSERT(FCL_String_concat_inline(base, arr, 2) == FCL_OK, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_len(base) == 4, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_cstr(base)[FCL_String_len(base)] == '\0', FCL_ERROR_GENERIC);

    /* copy_cstr should also terminate */
    FCL_String* c = FCL_String_copy_cstr(&g_genericAllocator, "CCC", 8);
    FCL_ASSERT(c != NULL, FCL_ERROR_GENERIC);
    FCL_ASSERT(FCL_String_cstr(c)[FCL_String_len(c)] == '\0', FCL_ERROR_GENERIC);

    free_s(a); free_s(b); free_s(base); free_s(c);
    printf("test_cstr_after_concat_and_copycstr_needs_nul passed.\n");
}

/* ---------- main ---------- */

int main(void) {
    test_create_basic();
    test_copy_cstr_in_bounds();
    test_copy_cstr_overflow_returns_null();
    test_copy_roundtrip();
    test_append_with_capacity_and_nul_skip();

    test_concat_inline_with_strings();
    test_concat_cstr_inline_and_errors();
    test_concat_view_inline();

    test_string_eql_semantics();

    test_find_and_find_last();
    test_find_all_and_errors();

    test_stringview_from_string_bounds();
    test_stringview_from_cstr_bounds_bug();
    test_stringview_eql_semantics();

    test_cstr_after_concat_and_copycstr_needs_nul();

    printf("All FCL_String tests finished.\n");
    return 0;
}
