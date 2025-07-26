#include "tests_common.h"

#include <assert.h>
#include <stdio.h>
#include "FCL_allocator.h"
#include "FCL_string.h"

void test_FCL_String()
{
    FCL_Allocator *allocator = &g_genericAllocator;

    // Test create
    FCL_String *str = FCL_String_create(allocator, 16);
    assert(str != NULL);
    assert(FCL_String_len(str) == 0);
    assert(FCL_String_capacity(str) == 16);

    // Test append
    assert(FCL_String_append(str, 'A') == FCL_OK);
    assert(FCL_String_append(str, 'B') == FCL_OK);
    assert(FCL_String_append(str, 'C') == FCL_OK);
    assert(FCL_String_len(str) == 3);
    assert(FCL_String_at(str, 0) == 'A');
    assert(FCL_String_at(str, 1) == 'B');
    assert(FCL_String_at(str, 2) == 'C');

    // Test cstr null termination
    const char *cstr = FCL_String_cstr(str);
    assert(cstr[0] == 'A');
    assert(cstr[1] == 'B');
    assert(cstr[2] == 'C');
    assert(cstr[3] == '\0');

    // Test copy
    FCL_String *copy = FCL_String_copy(allocator, str);
    assert(copy != NULL);
    assert(FCL_String_len(copy) == FCL_String_len(str));
    assert(FCL_String_eql(copy, str));

    // Test copy from cstr
    const char *testCstr = "Hello";
    FCL_String *str2 = FCL_String_copy_cstr(allocator, testCstr, 16);
    assert(str2 != NULL);
    assert(FCL_String_len(str2) == FCL_strlen(testCstr));
    assert(FCL_String_at(str2, 0) == 'H');

    // Test concat
    FCL_String *inputs[2] = { str, str2 };
    FCL_String *concat = FCL_String_concat(allocator, inputs, 2, 32);
    assert(concat != NULL);
    assert(FCL_String_len(concat) == FCL_String_len(str) + FCL_String_len(str2));

    // Test find
    size_t idx = FCL_String_find(str2, 0, FCL_String_len(str2), 'l');
    assert(idx == 2);

    // Test find_last
    idx = FCL_String_find_last(str2, 0, FCL_String_len(str2), 'l');
    assert(idx == 3);

    // Test find_all
    size_t out[8] = {};
    size_t count = FCL_String_find_all(str2, 0, FCL_String_len(str2), 'l', out, 8);
    assert(count == 2);
    assert(out[0] == 2);
    assert(out[1] == 3);

    // Test StringView from string
    FCL_StringView view = {};
    assert(FCL_StringView_from_string(&view, str2, 1, 3) == FCL_OK);
    assert(view.len == 3);
    assert(view.data[0] == 'e');

    // Test StringView eql
    FCL_StringView view2 = {};
    assert(FCL_StringView_from_string(&view2, str2, 1, 3) == FCL_OK);
    assert(FCL_StringView_eql(&view, &view2));

    // Test StringView vs String eql
    assert(FCL_StringView_string_eql(&view, str2) == false);

    // Cleanup
    FCL_allocator_free(allocator, str);
    FCL_allocator_free(allocator, copy);
    FCL_allocator_free(allocator, str2);
    FCL_allocator_free(allocator, concat);

    printf("All FCL_String tests passed!\n");
}

int main()
{
    test_FCL_String();
    return 0;
}
