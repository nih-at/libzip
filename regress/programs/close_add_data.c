/*
  close_add_data.c -- unit tests for zip_close() add_data() and write_cdir()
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
#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"
#include "zip.h"

static zip_source_t *create_pkware_deflate_archive(const char *plaintext, const char *password, time_t mtime) {
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *data_src;
    zip_t *za;
    zip_int64_t idx;

    zip_error_init(&error);
    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);

    data_src = zip_source_buffer(za, plaintext, strlen(plaintext), 0);
    assert_non_null(data_src);

    idx = zip_file_add(za, "secret.txt", data_src, 0);
    assert_true(idx >= 0);
    assert_int_equal(zip_set_file_compression(za, (zip_uint64_t)idx, ZIP_CM_DEFLATE, 0), 0);
    assert_int_equal(zip_file_set_encryption(za, (zip_uint64_t)idx, ZIP_EM_TRAD_PKWARE, password), 0);
    assert_int_equal(zip_file_set_mtime(za, (zip_uint64_t)idx, mtime, 0), 0);

    assert_int_equal(zip_close(za), 0);
    zip_error_fini(&error);
    return src;
}

static void test_pkware_passthrough_ignores_mtime_change(void **state) {
    const char *plaintext = "secret payload for pkware passthrough";
    const char *password = "secretpw";
    zip_error_t error;
    zip_source_t *src1;
    zip_source_t *src2;
    zip_source_t *copied_src;
    zip_t *za1;
    zip_t *za2;
    zip_t *za3;
    zip_stat_t st1;
    zip_stat_t st2;
    zip_int64_t idx;
    zip_file_t *zf;
    char buf[64];
    zip_int64_t n;

    (void)state;
    zip_error_init(&error);

    src1 = create_pkware_deflate_archive(plaintext, password, 1000000000);
    zip_source_keep(src1);
    za1 = zip_open_from_source(src1, ZIP_RDONLY, &error);
    assert_non_null(za1);
    assert_int_equal(zip_stat_index(za1, 0, 0, &st1), 0);

    src2 = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src2);
    zip_source_keep(src2);
    za2 = zip_open_from_source(src2, ZIP_TRUNCATE, &error);
    assert_non_null(za2);

    copied_src = zip_source_zip_file(za2, za1, 0, ZIP_FL_ENCRYPTED, 0, -1, NULL);
    assert_non_null(copied_src);

    idx = zip_file_add(za2, "copied.txt", copied_src, 0);
    assert_true(idx >= 0);
    assert_int_equal(zip_set_file_compression(za2, (zip_uint64_t)idx, ZIP_CM_DEFLATE, 0), 0);
    assert_int_equal(zip_file_set_encryption(za2, (zip_uint64_t)idx, ZIP_EM_TRAD_PKWARE, NULL), 0);
    assert_int_equal(zip_file_set_mtime(za2, (zip_uint64_t)idx, 1600000000, 0), 0);

    assert_int_equal(zip_close(za2), 0);
    zip_discard(za1);
    zip_source_free(src1);

    zip_source_keep(src2);
    za3 = zip_open_from_source(src2, ZIP_RDONLY | ZIP_CHECKCONS, &error);
    assert_non_null(za3);
    assert_int_equal(zip_stat_index(za3, 0, 0, &st2), 0);
    assert_int_equal(st2.mtime, st1.mtime);

    zf = zip_fopen_index_encrypted(za3, 0, 0, password);
    assert_non_null(zf);
    n = zip_fread(zf, buf, sizeof(buf) - 1);
    assert_int_equal(n, (zip_int64_t)strlen(plaintext));
    buf[n] = '\0';
    assert_string_equal(buf, plaintext);
    assert_int_equal(zip_fclose(zf), 0);

    zip_discard(za3);
    zip_source_free(src2);
    zip_error_fini(&error);
}

struct strip_mtime_ctx {
    zip_error_t error;
};

static zip_int64_t strip_mtime_callback(zip_source_t *src, void *ud, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct strip_mtime_ctx *ctx = (struct strip_mtime_ctx *)ud;

    switch (cmd) {
    case ZIP_SOURCE_STAT: {
        zip_stat_t *st;

        if (len < sizeof(*st)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        st = (zip_stat_t *)data;
        st->valid &= ~ZIP_STAT_MTIME;
        return (zip_int64_t)sizeof(*st);
    }

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_FREE:
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;

    case ZIP_SOURCE_SUPPORTS: {
        zip_int64_t mask = *(zip_int64_t *)data;
        return mask | zip_source_make_command_bitmap(ZIP_SOURCE_STAT, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, -1);
    }

    default:
        return zip_source_pass_to_lower_layer(src, data, len, cmd);
    }
}

static void test_pkware_passthrough_dostime_without_mtime(void **state) {
    const char *plaintext = "secret payload with dostime only";
    const char *password = "secretpw";
    zip_error_t error;
    zip_source_t *src1;
    zip_source_t *src2;
    zip_source_t *copied_src;
    zip_source_t *wrapped_src;
    struct strip_mtime_ctx *ctx;
    zip_t *za1;
    zip_t *za2;
    zip_t *za3;
    zip_stat_t st1;
    zip_stat_t st2;
    zip_int64_t idx;
    zip_file_t *zf;
    char buf[64];
    zip_int64_t n;

    (void)state;
    zip_error_init(&error);

    src1 = create_pkware_deflate_archive(plaintext, password, 1000000000);
    zip_source_keep(src1);
    za1 = zip_open_from_source(src1, ZIP_RDONLY, &error);
    assert_non_null(za1);
    assert_int_equal(zip_stat_index(za1, 0, 0, &st1), 0);

    src2 = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src2);
    zip_source_keep(src2);
    za2 = zip_open_from_source(src2, ZIP_TRUNCATE, &error);
    assert_non_null(za2);

    copied_src = zip_source_zip_file(za2, za1, 0, ZIP_FL_ENCRYPTED, 0, -1, NULL);
    assert_non_null(copied_src);

    ctx = (struct strip_mtime_ctx *)malloc(sizeof(*ctx));
    assert_non_null(ctx);
    zip_error_init(&ctx->error);
    wrapped_src = zip_source_layered(za2, copied_src, strip_mtime_callback, ctx);
    assert_non_null(wrapped_src);

    idx = zip_file_add(za2, "copied.txt", wrapped_src, 0);
    assert_true(idx >= 0);
    assert_int_equal(zip_set_file_compression(za2, (zip_uint64_t)idx, ZIP_CM_DEFLATE, 0), 0);
    assert_int_equal(zip_file_set_encryption(za2, (zip_uint64_t)idx, ZIP_EM_TRAD_PKWARE, NULL), 0);
    assert_int_equal(zip_file_set_mtime(za2, (zip_uint64_t)idx, 1600000000, 0), 0);

    assert_int_equal(zip_close(za2), 0);
    zip_discard(za1);
    zip_source_free(src1);

    zip_source_keep(src2);
    za3 = zip_open_from_source(src2, ZIP_RDONLY | ZIP_CHECKCONS, &error);
    assert_non_null(za3);
    assert_int_equal(zip_stat_index(za3, 0, 0, &st2), 0);
    assert_int_equal(st2.mtime, st1.mtime);

    zf = zip_fopen_index_encrypted(za3, 0, 0, password);
    assert_non_null(zf);
    n = zip_fread(zf, buf, sizeof(buf) - 1);
    assert_int_equal(n, (zip_int64_t)strlen(plaintext));
    buf[n] = '\0';
    assert_string_equal(buf, plaintext);
    assert_int_equal(zip_fclose(zf), 0);

    zip_discard(za3);
    zip_source_free(src2);
    zip_error_fini(&error);
}

struct failing_read_ctx {
    zip_error_t error;
    int read_failed;
};

static zip_int64_t failing_read_callback(void *ud, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct failing_read_ctx *ctx = (struct failing_read_ctx *)ud;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
        return 0;

    case ZIP_SOURCE_READ:
        ctx->read_failed = 1;
        zip_error_set(&ctx->error, ZIP_ER_READ, EIO);
        return -1;

    case ZIP_SOURCE_CLOSE:
        return 0;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st;

        if (ctx->read_failed) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        if (len < sizeof(*st)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        st = (zip_stat_t *)data;
        zip_stat_init(st);
        st->size = 16;
        st->valid = ZIP_STAT_SIZE;
        return (zip_int64_t)sizeof(*st);
    }

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_FREE:
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;

    case ZIP_SOURCE_SUPPORTS:
        return ZIP_SOURCE_SUPPORTS_READABLE;

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

static void test_add_data_preserves_copy_error(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *bad_src;
    struct failing_read_ctx *ctx;
    zip_t *za;

    (void)state;
    zip_error_init(&error);

    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);

    ctx = (struct failing_read_ctx *)malloc(sizeof(*ctx));
    assert_non_null(ctx);
    zip_error_init(&ctx->error);
    ctx->read_failed = 0;

    bad_src = zip_source_function(za, failing_read_callback, ctx);
    assert_non_null(bad_src);
    assert_true(zip_file_add(za, "fail.txt", bad_src, 0) >= 0);

    assert_int_equal(zip_close(za), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_READ);
    assert_int_equal(zip_error_code_system(zip_get_error(za)), EIO);

    zip_discard(za);
    zip_source_free(src);
    zip_error_fini(&error);
}

struct streaming_data_ctx {
    const char *data;
    size_t len;
    size_t pos;
    zip_error_t error;
};

static zip_int64_t streaming_data_callback(void *ud, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct streaming_data_ctx *ctx = (struct streaming_data_ctx *)ud;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
        ctx->pos = 0;
        return 0;

    case ZIP_SOURCE_READ: {
        size_t avail = ctx->len - ctx->pos;
        size_t n = len < avail ? (size_t)len : avail;

        if (n > 0) {
            memcpy(data, ctx->data + ctx->pos, n);
            ctx->pos += n;
        }
        return (zip_int64_t)n;
    }

    case ZIP_SOURCE_CLOSE:
        return 0;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st;

        if (len < sizeof(*st)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        st = (zip_stat_t *)data;
        zip_stat_init(st);
        /* Omit ZIP_STAT_SIZE so add_data() enables ZIP_FL_FORCE_ZIP64. */
        return (zip_int64_t)sizeof(*st);
    }

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_FREE:
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;

    case ZIP_SOURCE_SUPPORTS:
        return ZIP_SOURCE_SUPPORTS_READABLE;

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

struct regressing_tell_ctx {
    zip_error_t error;
    zip_uint64_t written;
    int tell_calls;
    int fail_tell_on_call;
    int regress_on_call;
};

static zip_int64_t regressing_tell_callback(void *ud, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct regressing_tell_ctx *ctx = (struct regressing_tell_ctx *)ud;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
    case ZIP_SOURCE_CLOSE:
    case ZIP_SOURCE_BEGIN_WRITE:
    case ZIP_SOURCE_COMMIT_WRITE:
    case ZIP_SOURCE_ROLLBACK_WRITE:
    case ZIP_SOURCE_REMOVE:
        return 0;

    case ZIP_SOURCE_READ:
        return 0;

    case ZIP_SOURCE_SEEK:
    case ZIP_SOURCE_SEEK_WRITE:
        return 0;

    case ZIP_SOURCE_TELL:
        return 0;

    case ZIP_SOURCE_WRITE:
        ctx->written += len;
        return (zip_int64_t)len;

    case ZIP_SOURCE_TELL_WRITE:
        ctx->tell_calls++;
        if (ctx->fail_tell_on_call > 0 && ctx->tell_calls == ctx->fail_tell_on_call) {
            zip_error_set(&ctx->error, ZIP_ER_TELL, EIO);
            return -1;
        }
        if (ctx->regress_on_call > 0 && ctx->tell_calls == ctx->regress_on_call) {
            return 0;
        }
        return (zip_int64_t)ctx->written;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st;

        if (len < sizeof(*st)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        st = (zip_stat_t *)data;
        zip_stat_init(st);
        st->size = 0;
        st->valid = ZIP_STAT_SIZE;
        return (zip_int64_t)sizeof(*st);
    }

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_FREE:
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;

    case ZIP_SOURCE_SUPPORTS:
        return ZIP_SOURCE_SUPPORTS_WRITABLE;

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

static void test_add_data_rejects_write_tell_regression(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *data_src;
    struct regressing_tell_ctx *ctx;
    struct streaming_data_ctx *data_ctx;
    zip_t *za;

    (void)state;
    zip_error_init(&error);

    ctx = (struct regressing_tell_ctx *)malloc(sizeof(*ctx));
    assert_non_null(ctx);
    zip_error_init(&ctx->error);
    ctx->written = 0;
    ctx->tell_calls = 0;
    ctx->fail_tell_on_call = 0;
    /* Call 1: de->offset, Call 2: offstart, Call 3: offdata, Call 4: offend. */
    ctx->regress_on_call = 4;

    src = zip_source_function_create(regressing_tell_callback, ctx, &error);
    assert_non_null(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);

    data_ctx = (struct streaming_data_ctx *)malloc(sizeof(*data_ctx));
    assert_non_null(data_ctx);
    zip_error_init(&data_ctx->error);
    data_ctx->data = "payload";
    data_ctx->len = 7;
    data_ctx->pos = 0;

    data_src = zip_source_function(za, streaming_data_callback, data_ctx);
    assert_non_null(data_src);
    assert_true(zip_file_add(za, "a.txt", data_src, 0) >= 0);

    assert_int_equal(zip_close(za), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_INTERNAL);

    zip_discard(za);
    zip_error_fini(&error);
}

static void test_write_cdir_propagates_tell_error(void **state) {
    zip_error_t error;
    zip_source_t *src;
    struct regressing_tell_ctx *ctx;
    zip_t *za;

    (void)state;
    zip_error_init(&error);

    ctx = (struct regressing_tell_ctx *)malloc(sizeof(*ctx));
    assert_non_null(ctx);
    zip_error_init(&ctx->error);
    ctx->written = 0;
    ctx->tell_calls = 0;
    /* Empty archive kept on disk: first tell_write is inside write_cdir(). */
    ctx->fail_tell_on_call = 1;
    ctx->regress_on_call = 0;

    src = zip_source_function_create(regressing_tell_callback, ctx, &error);
    assert_non_null(src);

    za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
    assert_non_null(za);
    assert_int_equal(zip_set_archive_flag(za, ZIP_AFL_CREATE_OR_KEEP_FILE_FOR_EMPTY_ARCHIVE, 1), 0);

    assert_int_equal(zip_close(za), -1);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_TELL);
    assert_int_equal(zip_error_code_system(zip_get_error(za)), EIO);

    zip_discard(za);
    zip_error_fini(&error);
}

int main(void) {
    /* clang-format off */
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_pkware_passthrough_ignores_mtime_change),
        cmocka_unit_test(test_pkware_passthrough_dostime_without_mtime),
        cmocka_unit_test(test_add_data_preserves_copy_error),
        cmocka_unit_test(test_add_data_rejects_write_tell_regression),
        cmocka_unit_test(test_write_cdir_propagates_tell_error),
    };
    /* clang-format on */

    return cmocka_run_group_tests(tests, NULL, NULL);
}
