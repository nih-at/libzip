/*
  realloc_array.c -- unit tests for checked array growth
  SPDX-License-Identifier: BSD-3-Clause
*/

#include "cmocka_utilities.h"
#include "zipint.h"

static void test_grow_pointer_array(void **state) {
    zip_uint64_t capacity = 0;
    zip_source_t **sources = NULL;
    zip_source_t **grown;
    zip_source_t source;

    (void)state;

    sources = ZIP_REALLOC_ARRAY(sources, capacity, 1, NULL);
    assert_non_null(sources);
    assert_int_equal(capacity, 1);
    sources[0] = &source;

    assert_ptr_equal(ZIP_REALLOC_ARRAY(sources, capacity, 0, NULL), sources);
    assert_int_equal(capacity, 1);

    grown = ZIP_REALLOC_ARRAY(sources, capacity, 2, NULL);
    assert_non_null(grown);
    assert_int_equal(capacity, 3);
    assert_ptr_equal(grown[0], &source);
    free(grown);
}

static void test_failed_growth_preserves_array(void **state) {
    zip_uint64_t capacity = 0;
    zip_uint64_t *offsets = NULL;
    zip_error_t error;

    (void)state;

    zip_error_init(&error);
    offsets = ZIP_REALLOC_ARRAY(offsets, capacity, 1, &error);
    assert_non_null(offsets);
    offsets[0] = 42;

    /* The element count would overflow. */
    assert_null(ZIP_REALLOC_ARRAY(offsets, capacity, ZIP_UINT64_MAX, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_MEMORY);
    assert_int_equal(capacity, 1);
    assert_int_equal(offsets[0], 42);
    zip_error_fini(&error);

    /* The count fits, but its byte size would overflow. */
    zip_error_init(&error);
    assert_null(ZIP_REALLOC_ARRAY(offsets, capacity, SIZE_MAX / sizeof(*offsets), &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_MEMORY);
    assert_int_equal(capacity, 1);
    assert_int_equal(offsets[0], 42);
    zip_error_fini(&error);
    free(offsets);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_grow_pointer_array),
        cmocka_unit_test(test_failed_growth_preserves_array),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
