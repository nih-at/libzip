/*
  source_buffer_args.c -- unit tests for zip_source_buffer NULL argument checks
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

#include "cmocka_utilities.h"

#include "zipint.h"

struct callback_case {
    zip_source_cmd_t cmd;
    zip_uint64_t len;
    bool open_read;
    bool open_write;
    zip_int64_t expected_result;
    int expected_error;
    const char *name;
};
typedef struct callback_case callback_case_t;

/* clang-format off */
const callback_case_t null_callback_cases[] = {
    { ZIP_SOURCE_READ, 0, true, false, 0, ZIP_ER_OK, "read_zero_null" },
    { ZIP_SOURCE_READ, 1, true, false, -1, ZIP_ER_INVAL, "read_nonzero_null" },
    { ZIP_SOURCE_WRITE, 0, false, true, 0, ZIP_ER_OK, "write_zero_null" },
    { ZIP_SOURCE_WRITE, 1, false, true, -1, ZIP_ER_INVAL, "write_nonzero_null" },
    { ZIP_SOURCE_STAT, sizeof(zip_stat_t), false, false, -1, ZIP_ER_INVAL, "stat_null" },
    { ZIP_SOURCE_GET_FILE_ATTRIBUTES, sizeof(zip_file_attributes_t), false, false, -1, ZIP_ER_INVAL, "get_file_attributes_null" },
};
/* clang-format on */

static const char *callback_case_name(void *state) {
    callback_case_t *test = (callback_case_t *)state;
    return test->name;
}

static void run_null_callback_case(void **state) {
    callback_case_t *test = (callback_case_t *)*state;
    zip_uint8_t byte = 0x42;
    zip_error_t error;
    zip_source_t *src;
    zip_int64_t result;

    zip_error_init(&error);
    src = zip_source_buffer_create(&byte, 1, 0, &error);
    assert_non_null(src);

    if (test->open_read) {
        assert_int_equal(zip_source_open(src), 0);
    }
    if (test->open_write) {
        assert_int_equal(zip_source_begin_write(src), 0);
    }

    result = _zip_source_call(src, NULL, test->len, test->cmd);
    assert_int_equal(result, test->expected_result);
    if (test->expected_result < 0) {
        assert_int_equal(zip_error_code_zip(zip_source_error(src)), test->expected_error);
    }

    if (test->open_read) {
        assert_int_equal(zip_source_close(src), 0);
    }
    if (test->open_write) {
        zip_source_rollback_write(src);
    }

    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_null_archive_wrappers(void **state) {
    zip_uint8_t byte = 0x42;
    zip_buffer_fragment_t frag;
    zip_t *null_za = NULL;

    (void)state;

    frag.data = &byte;
    frag.length = 1;

    assert_null(zip_source_buffer(null_za, &byte, 1, 0));
    assert_null(zip_source_buffer_fragment(null_za, &frag, 1, 0));
    assert_null(zip_source_buffer_with_attributes(null_za, &byte, 1, 0, NULL));
}

int main(void) {
    /* clang-format off */
    const struct CMUnitTest wrapper_tests[] = {
        cmocka_unit_test(test_null_archive_wrappers),
    };
    /* clang-format on */
    int result = 0;

    result |= cmocka_run_group_tests(wrapper_tests, NULL, NULL);
    result |= run_test_table("source_buffer_args", run_null_callback_case, callback_case_name, (void *)null_callback_cases, sizeof(null_callback_cases[0]), sizeof(null_callback_cases) / sizeof(null_callback_cases[0]));

    return result != 0 ? 1 : 0;
}
