/*
  source_seek_compute_offset.c -- unit tests for zip_source_seek_compute_offset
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

#include <stdio.h>

#include "cmocka_utilities.h"
#include "zip.h"

struct test_data {
    zip_uint64_t offset;
    zip_uint64_t length;
    zip_int64_t seek_offset;
    int whence;
    zip_int64_t expected_result;
    int expected_error;
    const char *name;
};
typedef struct test_data test_data_t;

/* clang-format off */
const test_data_t test_seek_compute_offset[] = {
    { 0, 10, 0, SEEK_SET, 0, ZIP_ER_OK, "set_start" },
    { 0, 10, 5, SEEK_SET, 5, ZIP_ER_OK, "set_middle" },
    { 0, 10, 10, SEEK_SET, 10, ZIP_ER_OK, "set_end" },
    { 0, 10, -1, SEEK_SET, -1, ZIP_ER_INVAL, "set_negative" },
    { 0, 10, 11, SEEK_SET, -1, ZIP_ER_INVAL, "set_past_end" },
    { 0, (zip_uint64_t)ZIP_INT64_MAX + 10, ZIP_INT64_MAX, SEEK_SET, ZIP_INT64_MAX, ZIP_ER_OK, "set_int64_max" },

    { 5, 10, 0, SEEK_CUR, 5, ZIP_ER_OK, "cur_zero" },
    { 5, 10, 5, SEEK_CUR, 10, ZIP_ER_OK, "cur_to_end" },
    { 5, 10, 6, SEEK_CUR, -1, ZIP_ER_INVAL, "cur_past_end" },
    { 5, 10, -5, SEEK_CUR, 0, ZIP_ER_OK, "cur_to_start" },
    { 5, 10, -6, SEEK_CUR, -1, ZIP_ER_INVAL, "cur_before_start" },
    { 0, ZIP_UINT64_MAX, -1, SEEK_CUR, -1, ZIP_ER_INVAL, "cur_zero_minus_1_uint64_max" },
    { 20, 10, -1, SEEK_CUR, -1, ZIP_ER_INVAL, "cur_above_length_remains_above" },
    { 20, 10, -10, SEEK_CUR, 10, ZIP_ER_OK, "cur_above_length_to_length" },
    { 20, 10, -15, SEEK_CUR, 5, ZIP_ER_OK, "cur_above_length_into_range" },

    { 0, 10, 0, SEEK_END, 10, ZIP_ER_OK, "end_zero" },
    { 0, 10, -10, SEEK_END, 0, ZIP_ER_OK, "end_to_start" },
    { 0, 10, -11, SEEK_END, -1, ZIP_ER_INVAL, "end_before_start" },
    { 0, 10, 1, SEEK_END, -1, ZIP_ER_INVAL, "end_past_end" },
    { 0, 0, -1, SEEK_END, -1, ZIP_ER_INVAL, "end_empty_minus_1" },
    { 0, 0, ZIP_INT64_MIN, SEEK_END, -1, ZIP_ER_INVAL, "end_empty_int64_min" },
    { 0, (zip_uint64_t)ZIP_INT64_MAX + 10, -1, SEEK_END, -1, ZIP_ER_INVAL, "end_negative_still_above_int64_max" },
    { 0, (zip_uint64_t)ZIP_INT64_MAX + 10, -10, SEEK_END, ZIP_INT64_MAX, ZIP_ER_OK, "end_negative_to_int64_max" },
    { 0, (zip_uint64_t)ZIP_INT64_MAX + 6, ZIP_INT64_MIN, SEEK_END, 5, ZIP_ER_OK, "end_int64_min_valid" },
    { 0, (zip_uint64_t)ZIP_INT64_MAX, ZIP_INT64_MIN, SEEK_END, -1, ZIP_ER_INVAL, "end_int64_min_underflow" },

    { 0, 10, 0, 99, -1, ZIP_ER_INVAL, "invalid_whence" },
};
/* clang-format on */

static const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

static void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    zip_error_t error;
    zip_source_args_seek_t args;
    zip_int64_t result;

    zip_error_init(&error);
    args.offset = test->seek_offset;
    args.whence = test->whence;

    result = zip_source_seek_compute_offset(test->offset, test->length, &args, sizeof(args), &error);

    assert_int_equal(result, test->expected_result);
    assert_int_equal(zip_error_code_zip(&error), test->expected_error);

    zip_error_fini(&error);
}

int main(void) {
    return run_test_table("source_seek_compute_offset", run_test, test_name, (void *)test_seek_compute_offset, sizeof(test_seek_compute_offset[0]), sizeof(test_seek_compute_offset) / sizeof(test_seek_compute_offset[0]));
}
