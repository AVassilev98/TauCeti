#include "tests_common.h"
#include "assert.h"
#define FCL_SPAN_TYPE int
#include "FCL_span.h"
#define FCL_SPAN_TYPE double
#include "FCL_span.h"

int main() {
    int arr[] = {1, 2, 3, 4, 5};
    FCL_int_Span span = fcl_int_span_make(arr, 5);

    FCL_ASSERT(span.count == 5, FCL_ERROR_GENERIC);

    double dblArr[] = {1, 2, 3, 4, 5};
    FCL_double_Span span_double = fcl_double_span_make(dblArr, 5);

    FCL_ASSERT(span_double.count == 5, FCL_ERROR_GENERIC);

    printf("✅ All tests passed!\n");
    return 0;
}