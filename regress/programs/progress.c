/*
  progress.c -- unit tests for progress callback state initialization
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
#include "zip.h"

struct progress_record {
    size_t count;
    double values[32];
};

static void record_progress(zip_t *za, double progress, void *ud) {
    struct progress_record *rec = (struct progress_record *)ud;

    (void)za;
    assert_true(progress >= 0.0 && progress <= 1.0);
    if (rec->count > 0) {
        assert_true(progress >= rec->values[rec->count - 1]);
    }
    if (rec->count < sizeof(rec->values) / sizeof(rec->values[0])) {
        rec->values[rec->count++] = progress;
    }
}

static int cancel_registers_progress(zip_t *za, void *ud) {
    struct progress_record *rec = (struct progress_record *)ud;

    assert_int_equal(zip_register_progress_callback_with_state(za, 0.01, record_progress, NULL, rec), 0);
    return 0;
}

static int cancel_after_first_subrange(zip_t *za, void *ud) {
    int *calls = (int *)ud;

    (void)za;
    (*calls)++;
    /* Cancel on the second call (first entry's subrange update). */
    return *calls >= 2 ? 1 : 0;
}

static void test_progress_empty_archive(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;
    struct progress_record rec;

    (void)state;
    memset(&rec, 0, sizeof(rec));
    zip_error_init(&error);

    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);
    assert_int_equal(zip_set_archive_flag(za, ZIP_AFL_CREATE_OR_KEEP_FILE_FOR_EMPTY_ARCHIVE, 1), 0);
    assert_int_equal(zip_register_progress_callback_with_state(za, 0.01, record_progress, NULL, &rec), 0);

    assert_int_equal(zip_close(za), 0);
    assert_int_equal(rec.count, 2);
    assert_true(rec.values[0] == 0.0);
    assert_true(rec.values[1] == 1.0);

    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_progress_registered_in_cancel(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *data_src;
    zip_t *za;
    struct progress_record rec;

    (void)state;
    memset(&rec, 0, sizeof(rec));
    zip_error_init(&error);

    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);

    data_src = zip_source_buffer(za, "hello world", 11, 0);
    assert_non_null(data_src);
    assert_true(zip_file_add(za, "a.txt", data_src, 0) >= 0);
    assert_int_equal(zip_register_cancel_callback_with_state(za, cancel_registers_progress, NULL, &rec), 0);

    assert_int_equal(zip_close(za), 0);
    assert_true(rec.count >= 1);
    assert_true(rec.values[rec.count - 1] == 1.0);

    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_progress_reset_after_failed_close(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *data_src;
    zip_t *za;
    struct progress_record rec;
    int cancel_calls;

    (void)state;
    memset(&rec, 0, sizeof(rec));
    cancel_calls = 0;
    zip_error_init(&error);

    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);

    data_src = zip_source_buffer(za, "first", 5, 0);
    assert_non_null(data_src);
    assert_true(zip_file_add(za, "a.txt", data_src, 0) >= 0);

    data_src = zip_source_buffer(za, "second", 6, 0);
    assert_non_null(data_src);
    assert_true(zip_file_add(za, "b.txt", data_src, 0) >= 0);

    assert_int_equal(zip_register_progress_callback_with_state(za, 0.01, record_progress, NULL, &rec), 0);
    assert_int_equal(zip_register_cancel_callback_with_state(za, cancel_after_first_subrange, NULL, &cancel_calls), 0);

    assert_int_equal(zip_close(za), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_CANCELLED);

    assert_int_equal(zip_register_cancel_callback_with_state(za, NULL, NULL, NULL), 0);
    assert_int_equal(zip_delete(za, 0), 0);
    assert_int_equal(zip_delete(za, 1), 0);
    assert_int_equal(zip_set_archive_flag(za, ZIP_AFL_CREATE_OR_KEEP_FILE_FOR_EMPTY_ARCHIVE, 1), 0);

    memset(&rec, 0, sizeof(rec));
    assert_int_equal(zip_close(za), 0);
    assert_int_equal(rec.count, 2);
    assert_true(rec.values[0] == 0.0);
    assert_true(rec.values[1] == 1.0);

    zip_source_free(src);
    zip_error_fini(&error);
}

int main(void) {
    /* clang-format off */
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_progress_empty_archive),
        cmocka_unit_test(test_progress_registered_in_cancel),
        cmocka_unit_test(test_progress_reset_after_failed_close),
    };
    /* clang-format on */

    return cmocka_run_group_tests(tests, NULL, NULL);
}
