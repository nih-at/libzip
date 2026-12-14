/*
  source_file_common.c -- tests for zip_source_file_common bounds and error handling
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

#include "zipint.h"
#include "zip_source_file.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "cmocka_utilities.h"

struct mock_file_state {
    bool regular_file;
    zip_uint64_t stat_size;
    zip_int64_t read_return;
    bool clamp_read_to_len;
    int read_zip_err;
    int read_sys_err;
    int read_errno;
    bool seek_succeeds;
    unsigned int read_calls;
    unsigned int close_calls;
};
typedef struct mock_file_state mock_file_state_t;

static void mock_close(zip_source_file_context_t *ctx) {
    mock_file_state_t *st = (mock_file_state_t *)ctx->ops_userdata;
    st->close_calls++;
}

static zip_int64_t mock_read(zip_source_file_context_t *ctx, void *buf, zip_uint64_t len) {
    mock_file_state_t *st = (mock_file_state_t *)ctx->ops_userdata;
    zip_uint64_t bounded_len = len > (zip_uint64_t)ZIP_INT64_MAX ? (zip_uint64_t)ZIP_INT64_MAX : len;
    (void)buf;
    st->read_calls++;
    if (st->read_return < 0) {
        errno = st->read_errno;
        if (st->read_zip_err != ZIP_ER_OK) {
            zip_error_set(&ctx->error, st->read_zip_err, st->read_sys_err);
        }
        return -1;
    }
    if (st->clamp_read_to_len && (zip_uint64_t)st->read_return > bounded_len) {
        return (zip_int64_t)bounded_len;
    }
    return st->read_return;
}

static bool mock_seek(zip_source_file_context_t *ctx, void *f, zip_int64_t offset, int whence) {
    mock_file_state_t *st = (mock_file_state_t *)ctx->ops_userdata;
    (void)f;
    (void)offset;
    (void)whence;
    if (!st->seek_succeeds) {
        zip_error_set(&ctx->error, ZIP_ER_SEEK, ESPIPE);
        return false;
    }
    return true;
}

static bool mock_stat(zip_source_file_context_t *ctx, zip_source_file_stat_t *st) {
    mock_file_state_t *mock = (mock_file_state_t *)ctx->ops_userdata;
    st->exists = true;
    st->regular_file = mock->regular_file;
    st->size = mock->regular_file ? mock->stat_size : 0;
    st->mtime = 0;
    return true;
}

static void init_mock_ops(zip_source_file_operations_t *ops) {
    memset(ops, 0, sizeof(*ops));
    ops->close = mock_close;
    ops->read = mock_read;
    ops->seek = mock_seek;
    ops->stat = mock_stat;
}

struct create_bounds_case {
    bool regular_file;
    zip_uint64_t stat_size;
    zip_uint64_t start;
    zip_int64_t len;
    bool expect_success;
    int expected_error;
    const char *name;
};
typedef struct create_bounds_case create_bounds_case_t;

/* clang-format off */
static const create_bounds_case_t test_create_bounds[] = {
    { false, 0, 0x5000000000000000ULL, 0x5000000000000000LL, false, ZIP_ER_INVAL, "non_regular_start_plus_len_above_int64_max" },
    { false, 0, 0x7fffffffffffffffULL, 1, false, ZIP_ER_INVAL, "non_regular_int64_max_plus_1" },
    { false, 0, 0x4000000000000000ULL, 0x3fffffffffffffffLL, true, ZIP_ER_OK, "non_regular_start_plus_len_at_int64_max" },
    { true, (zip_uint64_t)ZIP_INT64_MAX + 0x10, 0x20, 0, false, ZIP_ER_INVAL, "regular_stat_size_above_int64_max" },
    { true, (zip_uint64_t)ZIP_INT64_MAX + 0x10, 0x20, ZIP_LENGTH_UNCHECKED, true, ZIP_ER_OK, "regular_unchecked_ignores_huge_stat_size" },
    { true, 0x20, 0x40, 0, false, ZIP_ER_INVAL, "regular_start_above_stat_size" },
    { true, 0x100, 0x40, 0x80, true, ZIP_ER_OK, "regular_valid_slice" },
};
/* clang-format on */

static const char *create_bounds_name(void *state) {
    create_bounds_case_t *tc = (create_bounds_case_t *)state;
    return tc->name;
}

static void run_test_create_bounds(void **state) {
    create_bounds_case_t *tc = (create_bounds_case_t *)*state;
    zip_source_file_operations_t ops;
    mock_file_state_t mock;
    zip_error_t error;
    int dummy_handle = 1;
    zip_source_t *zs;

    init_mock_ops(&ops);
    memset(&mock, 0, sizeof(mock));
    mock.regular_file = tc->regular_file;
    mock.stat_size = tc->stat_size;
    mock.seek_succeeds = true;

    zip_error_init(&error);
    /* Note: zip_source_file_common_new sets ctx->close_file = false until creation succeeds,
       so ownership of file remains with the caller on every failure path. */
    zs = zip_source_file_common_new(NULL, &dummy_handle, tc->start, tc->len, NULL, &ops, &mock, &error);

    if (tc->expect_success) {
        assert_non_null(zs);
        assert_int_equal(zip_error_code_zip(&error), ZIP_ER_OK);
        zip_source_free(zs);
        assert_int_equal(mock.close_calls, 1);
    }
    else {
        assert_null(zs);
        assert_int_equal(zip_error_code_zip(&error), tc->expected_error);
        assert_int_equal(mock.close_calls, 0);
    }

    zip_error_fini(&error);
}

enum stream_scenario {
    SCENARIO_TELL_BOUNDARY_AND_OVERFLOW,
    SCENARIO_READ_OFFSET_MAX_CLAMP,
    SCENARIO_OVERREAD_GUARD,
    SCENARIO_PRESERVE_BACKEND_ERROR_AND_CLEAR_STALE
};

struct stream_read_case {
    enum stream_scenario scenario;
    const char *name;
};
typedef struct stream_read_case stream_read_case_t;

/* clang-format off */
static const stream_read_case_t test_stream_reads[] = {
    { SCENARIO_TELL_BOUNDARY_AND_OVERFLOW, "tell_at_int64_max_and_overflow_above" },
    { SCENARIO_READ_OFFSET_MAX_CLAMP, "read_offset_clamps_at_uint64_max_without_desync" },
    { SCENARIO_OVERREAD_GUARD, "ops_read_exceeds_requested_length" },
    { SCENARIO_PRESERVE_BACKEND_ERROR_AND_CLEAR_STALE, "ops_read_preserves_backend_error_and_clears_stale" },
};
/* clang-format on */

static const char *stream_read_name(void *state) {
    stream_read_case_t *tc = (stream_read_case_t *)state;
    return tc->name;
}

static void run_test_stream_reads(void **state) {
    stream_read_case_t *tc = (stream_read_case_t *)*state;
    zip_source_file_operations_t ops;
    mock_file_state_t mock;
    zip_error_t error;
    int dummy_handle = 1;
    zip_uint8_t buf[16];
    zip_source_t *zs;

    init_mock_ops(&ops);
    memset(&mock, 0, sizeof(mock));
    mock.clamp_read_to_len = true;
    mock.seek_succeeds = true;

    zip_error_init(&error);
    zs = zip_source_file_common_new(NULL, &dummy_handle, 0, ZIP_LENGTH_UNCHECKED, NULL, &ops, &mock, &error);
    assert_non_null(zs);
    assert_int_equal(zip_source_open(zs), 0);

    switch (tc->scenario) {
    case SCENARIO_PRESERVE_BACKEND_ERROR_AND_CLEAR_STALE:
        /* 1. Backend explicitly sets ctx->error while errno is 0 -> preserved. */
        mock.read_return = -1;
        mock.read_zip_err = ZIP_ER_READ;
        mock.read_sys_err = EIO;
        mock.read_errno = 0;
        assert_int_equal(zip_source_read(zs, buf, sizeof(buf)), -1);
        assert_int_equal(zip_error_code_zip(zip_source_error(zs)), ZIP_ER_READ);
        assert_int_equal(zip_error_code_system(zip_source_error(zs)), EIO);

        /* Reopen to reset source->had_read_error while keeping ctx->error dirty from a failed seek on a fresh regular source. */
        assert_int_equal(zip_source_close(zs), 0);
        assert_int_equal(zip_source_open(zs), 0);
        /* 2. Backend does NOT call zip_error_set, sets errno = EACCES -> stale EIO must NOT mask EACCES. */
        mock.read_zip_err = ZIP_ER_OK;
        mock.read_sys_err = 0;
        mock.read_errno = EACCES;
        assert_int_equal(zip_source_read(zs, buf, sizeof(buf)), -1);
        assert_int_equal(zip_error_code_zip(zip_source_error(zs)), ZIP_ER_READ);
        assert_int_equal(zip_error_code_system(zip_source_error(zs)), EACCES);
        break;

    case SCENARIO_OVERREAD_GUARD:
        mock.read_return = 4;
        assert_int_equal(zip_source_read(zs, buf, 4), 4);
        assert_int_equal(zip_source_tell(zs), 4);
        mock.clamp_read_to_len = false;
        mock.read_return = 0x20;
        assert_int_equal(zip_source_read(zs, buf, 0x10), -1);
        assert_int_equal(zip_error_code_zip(zip_source_error(zs)), ZIP_ER_INTERNAL);
        assert_int_equal(zip_source_tell(zs), 4);
        break;

    case SCENARIO_TELL_BOUNDARY_AND_OVERFLOW:
        /* Single read of 0x7fffffffffffffff (ZIP_INT64_MAX): tell succeeds at exact boundary. */
        mock.read_return = ZIP_INT64_MAX;
        assert_true(zip_source_read(zs, buf, (zip_uint64_t)ZIP_INT64_MAX) == ZIP_INT64_MAX);
        assert_true(zip_source_tell(zs) == ZIP_INT64_MAX);
        /* Advance by 1 more byte to ZIP_INT64_MAX + 1 (0x8000000000000000ULL): tell fails with EOVERFLOW. */
        mock.read_return = 1;
        assert_true(zip_source_read(zs, buf, 1) == 1);
        assert_int_equal(zip_source_tell(zs), -1);
        assert_int_equal(zip_error_code_zip(zip_source_error(zs)), ZIP_ER_TELL);
        assert_int_equal(zip_error_code_system(zip_source_error(zs)), EOVERFLOW);
        break;

    case SCENARIO_READ_OFFSET_MAX_CLAMP:
        mock.read_return = 0x7ffffffffffffff0LL;
        assert_true(zip_source_read(zs, buf, 0x7ffffffffffffff0ULL) == 0x7ffffffffffffff0LL);
        assert_true(zip_source_read(zs, buf, 0x7ffffffffffffff0ULL) == 0x7ffffffffffffff0LL);
        /* Offset is 0xffffffffffffffe0; reading 0x1f reaches ZIP_UINT64_MAX (0xffffffffffffffff). */
        mock.read_return = 0x1f;
        assert_true(zip_source_read(zs, buf, 0x1f) == 0x1f);
        assert_int_equal(mock.read_calls, 3);
        /* Zero-length read at ZIP_UINT64_MAX is a no-op. */
        assert_int_equal(zip_source_read(zs, buf, 0), 0);
        /* Non-zero read at ZIP_UINT64_MAX fails with EOVERFLOW before invoking ops->read. */
        assert_int_equal(zip_source_read(zs, buf, 1), -1);
        assert_int_equal(mock.read_calls, 3);
        assert_int_equal(zip_error_code_zip(zip_source_error(zs)), ZIP_ER_READ);
        assert_int_equal(zip_error_code_system(zip_source_error(zs)), EOVERFLOW);
        break;
    }

    assert_int_equal(zip_source_close(zs), 0);
    zip_source_free(zs);
    assert_int_equal(mock.close_calls, 1);
    zip_error_fini(&error);
}

int main(void) {
    int ret;

    ret = run_test_table("source_file_common_create_bounds", run_test_create_bounds, create_bounds_name, (void *)test_create_bounds, sizeof(test_create_bounds[0]), sizeof(test_create_bounds) / sizeof(test_create_bounds[0]));
    ret |= run_test_table("source_file_common_stream_reads", run_test_stream_reads, stream_read_name, (void *)test_stream_reads, sizeof(test_stream_reads[0]), sizeof(test_stream_reads) / sizeof(test_stream_reads[0]));

    return ret;
}
