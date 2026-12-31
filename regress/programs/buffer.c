/*
  buffer.c -- unit tests for internal buffer bounds and state invariants
  Copyright (C) 2026 Dieter Baron and Thomas Klausner

  This file is part of libzip, a library to manipulate ZIP archives.
  The authors can be contacted at <info@libzip.org>

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:
  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.
  3. The names of the authors may not be used to endorse or promote
     products derived from this software without specific prior
     written permission.

  THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS
  OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
  GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
  IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
  OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include <string.h>

#include "cmocka_utilities.h"

#include "zipint.h"

static void test_skip_preserves_error_state(void **state) {
    zip_uint8_t raw[4] = {1, 2, 3, 4};
    zip_buffer_t *buffer;

    (void)state;

    buffer = _zip_buffer_new(raw, sizeof(raw));
    assert_non_null(buffer);

    assert_null(_zip_buffer_get(buffer, sizeof(raw) + 1));
    assert_false(_zip_buffer_ok(buffer));

    assert_int_equal(_zip_buffer_skip(buffer, 1), -1);
    assert_false(_zip_buffer_ok(buffer));

    assert_int_equal(_zip_buffer_skip(buffer, 0), -1);
    assert_false(_zip_buffer_ok(buffer));

    _zip_buffer_free(buffer);
}

static void test_skip_bounds_and_overflow(void **state) {
    zip_uint8_t raw[8] = {0, 1, 2, 3, 4, 5, 6, 7};
    zip_buffer_t *buffer;

    (void)state;

    buffer = _zip_buffer_new(raw, sizeof(raw));
    assert_non_null(buffer);

    assert_int_equal(_zip_buffer_skip(buffer, 3), 0);
    assert_true(_zip_buffer_ok(buffer));
    assert_int_equal(_zip_buffer_offset(buffer), 3);

    assert_int_equal(_zip_buffer_skip(buffer, ZIP_UINT64_MAX), -1);
    assert_false(_zip_buffer_ok(buffer));

    _zip_buffer_free(buffer);

    buffer = _zip_buffer_new(raw, sizeof(raw));
    assert_non_null(buffer);

    assert_int_equal(_zip_buffer_skip(buffer, 4), 0);
    assert_int_equal(_zip_buffer_skip(buffer, 5), -1);
    assert_false(_zip_buffer_ok(buffer));

    _zip_buffer_free(buffer);
}

static void test_put_zero_length_null_src(void **state) {
    zip_uint8_t raw[4] = {0xaa, 0xbb, 0xcc, 0xdd};
    zip_buffer_t *buffer;

    (void)state;

    buffer = _zip_buffer_new(raw, sizeof(raw));
    assert_non_null(buffer);

    assert_int_equal(_zip_buffer_put(buffer, NULL, 0), 0);
    assert_true(_zip_buffer_ok(buffer));
    assert_int_equal(_zip_buffer_offset(buffer), 0);
    assert_int_equal(raw[0], 0xaa);

    _zip_buffer_free(buffer);
}

static void test_write_buffer_exact(void **state) {
    zip_uint8_t raw[4];
    zip_buffer_t *buffer;
    zip_source_t *src;
    zip_t *za;

    (void)state;

    src = zip_source_buffer_create(NULL, 0, 0, NULL);
    assert_non_null(src);
    za = zip_open_from_source(src, ZIP_CREATE, NULL);
    assert_non_null(za);
    assert_int_equal(zip_source_begin_write(src), 0);
    buffer = _zip_buffer_new(raw, sizeof(raw));
    assert_non_null(buffer);

    /* A valid but incomplete record must not reach the source. */
    assert_int_equal(_zip_buffer_put_16(buffer, 1), 0);
    assert_true(_zip_buffer_ok(buffer));
    assert_int_equal(_zip_write_buffer_exact(za, buffer), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_INTERNAL);
    assert_int_equal(zip_source_tell_write(src), 0);
    zip_error_clear(za);

    assert_int_equal(_zip_buffer_put_16(buffer, 2), 0);
    assert_int_equal(_zip_write_buffer_exact(za, buffer), 0);
    assert_int_equal(zip_source_tell_write(src), sizeof(raw));

    /* Reaching the end is insufficient if a later put failed. */
    assert_int_equal(_zip_buffer_put_16(buffer, 3), -1);
    assert_int_equal(_zip_write_buffer_exact(za, buffer), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_INTERNAL);
    assert_int_equal(zip_source_tell_write(src), sizeof(raw));

    _zip_buffer_free(buffer);
    zip_source_rollback_write(src);
    zip_discard(za);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_skip_preserves_error_state),
        cmocka_unit_test(test_skip_bounds_and_overflow),
        cmocka_unit_test(test_put_zero_length_null_src),
        cmocka_unit_test(test_write_buffer_exact),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
