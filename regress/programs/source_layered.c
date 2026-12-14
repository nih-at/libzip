/*
  source_layered.c -- unit tests for zip_source_layered_create and zip_error_to_data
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

#include <errno.h>
#include <stdio.h>

#include "cmocka_utilities.h"
#include "zip.h"

struct layered_test_ctx {
    zip_error_t error;
    int error_cb_calls;
    zip_uint64_t error_cb_len;
    int fail_error_cmd;
};

static zip_int64_t failing_supports_cb(zip_source_t *src, void *ud, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct layered_test_ctx *ctx = (struct layered_test_ctx *)ud;

    (void)src;

    switch (cmd) {
    case ZIP_SOURCE_SUPPORTS:
        return -1;

    case ZIP_SOURCE_ERROR:
        ctx->error_cb_calls++;
        ctx->error_cb_len = len;
        if (ctx->fail_error_cmd) {
            return -1;
        }
        return zip_error_to_data(&ctx->error, data, len);

    default:
        return -1;
    }
}

static void test_layered_create_null_error_on_supports_failure(void **state) {
    zip_source_t *base;
    zip_source_t *layered;
    struct layered_test_ctx ctx;

    (void)state;

    base = zip_source_buffer_create("data", 4, 0, NULL);
    assert_non_null(base);

    zip_error_init(&ctx.error);
    zip_error_set(&ctx.error, ZIP_ER_OPNOTSUPP, 0);
    ctx.error_cb_calls = 0;
    ctx.error_cb_len = 0;
    ctx.fail_error_cmd = 0;

    layered = zip_source_layered_create(base, failing_supports_cb, &ctx, NULL);
    assert_null(layered);
    assert_int_equal(ctx.error_cb_calls, 0);

    zip_error_fini(&ctx.error);
    zip_source_free(base);
}

static void test_layered_create_propagates_error_via_int_pair(void **state) {
    zip_source_t *base;
    zip_source_t *layered;
    zip_error_t error;
    struct layered_test_ctx ctx;

    (void)state;

    base = zip_source_buffer_create("data", 4, 0, NULL);
    assert_non_null(base);

    zip_error_init(&error);
    zip_error_set(&error, ZIP_ER_READ, EIO);
    (void)zip_error_strerror(&error);

    zip_error_init(&ctx.error);
    zip_error_set(&ctx.error, ZIP_ER_OPNOTSUPP, 0);
    ctx.error_cb_calls = 0;
    ctx.error_cb_len = 0;
    ctx.fail_error_cmd = 0;

    layered = zip_source_layered_create(base, failing_supports_cb, &ctx, &error);
    assert_null(layered);
    assert_int_equal(ctx.error_cb_calls, 1);
    assert_int_equal(ctx.error_cb_len, sizeof(int) * 2);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_OPNOTSUPP);
    assert_int_equal(zip_error_code_system(&error), 0);

    zip_error_fini(&ctx.error);
    zip_error_fini(&error);
    zip_source_free(base);
}

static void test_layered_create_fallback_error_when_error_cb_fails(void **state) {
    zip_source_t *base;
    zip_source_t *layered;
    zip_error_t error;
    struct layered_test_ctx ctx;

    (void)state;

    base = zip_source_buffer_create("data", 4, 0, NULL);
    assert_non_null(base);

    zip_error_init(&error);
    zip_error_init(&ctx.error);
    ctx.error_cb_calls = 0;
    ctx.error_cb_len = 0;
    ctx.fail_error_cmd = 1;

    layered = zip_source_layered_create(base, failing_supports_cb, &ctx, &error);
    assert_null(layered);
    assert_int_equal(ctx.error_cb_calls, 1);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);

    zip_error_fini(&ctx.error);
    zip_error_fini(&error);
    zip_source_free(base);
}

static void test_layered_create_null_arguments(void **state) {
    zip_source_t *base;
    zip_source_t *null_src = NULL;
    zip_source_layered_callback null_cb = NULL;
    zip_error_t error;

    (void)state;

    base = zip_source_buffer_create("data", 4, 0, NULL);
    assert_non_null(base);

    zip_error_init(&error);
    assert_null(zip_source_layered_create(null_src, failing_supports_cb, NULL, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);

    zip_error_fini(&error);
    zip_error_init(&error);
    assert_null(zip_source_layered_create(base, null_cb, NULL, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);

    zip_error_fini(&error);
    zip_source_free(base);
}

static void test_error_to_data_null_guards(void **state) {
    zip_error_t error;
    zip_error_t *null_error = NULL;
    void *null_data = NULL;
    int buf[2];

    (void)state;

    zip_error_init(&error);
    zip_error_set(&error, ZIP_ER_INVAL, 0);

    assert_int_equal(zip_error_to_data(&error, null_data, sizeof(buf)), -1);
    assert_int_equal(zip_error_to_data(null_error, buf, sizeof(buf)), -1);
    assert_int_equal(zip_error_to_data(&error, buf, sizeof(int) * 2 - 1), -1);

    assert_int_equal(zip_error_to_data(&error, buf, sizeof(buf)), sizeof(int) * 2);
    assert_int_equal(buf[0], ZIP_ER_INVAL);
    assert_int_equal(buf[1], 0);

    zip_error_fini(&error);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_layered_create_null_error_on_supports_failure),
        cmocka_unit_test(test_layered_create_propagates_error_via_int_pair),
        cmocka_unit_test(test_layered_create_fallback_error_when_error_cb_fails),
        cmocka_unit_test(test_layered_create_null_arguments),
        cmocka_unit_test(test_error_to_data_null_guards),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
