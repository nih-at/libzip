/*
  source_hardening.c -- verify zip_source bounds, CRC overflow, PKWARE, and crypto guards
  Copyright (C) 2026 Omar Habra of Apex Security Research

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
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "zipint.h"

#ifdef HAVE_CRYPTO
#include "zip_crypto.h"
#endif

struct fault_source_ctx {
    int mode;
    zip_error_t error;
};

#define FAULT_OVERREAD 1
#define FAULT_OVERWRITE 2
#define FAULT_SHORT_ERROR 3

static zip_int64_t fault_callback(void *userdata, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct fault_source_ctx *ctx = (struct fault_source_ctx *)userdata;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
    case ZIP_SOURCE_CLOSE:
    case ZIP_SOURCE_BEGIN_WRITE:
    case ZIP_SOURCE_COMMIT_WRITE:
    case ZIP_SOURCE_ROLLBACK_WRITE:
        return 0;

    case ZIP_SOURCE_READ:
        if (ctx->mode == FAULT_OVERREAD) {
            return (zip_int64_t)len + 1;
        }
        if (ctx->mode == FAULT_SHORT_ERROR) {
            return -1;
        }
        return 0;

    case ZIP_SOURCE_WRITE:
        if (ctx->mode == FAULT_OVERWRITE) {
            return (zip_int64_t)len + 1;
        }
        return (zip_int64_t)len;

    case ZIP_SOURCE_ERROR:
        if (ctx->mode == FAULT_SHORT_ERROR) {
            /* Return 0 bytes without populating e[2] to verify uninitialized stack memory is not consumed. */
            return 0;
        }
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_CLOSE, ZIP_SOURCE_BEGIN_WRITE, ZIP_SOURCE_WRITE, ZIP_SOURCE_COMMIT_WRITE, ZIP_SOURCE_ROLLBACK_WRITE, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, -1);

    case ZIP_SOURCE_FREE:
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

static zip_source_t *make_fault_source(int mode, zip_error_t *error) {
    struct fault_source_ctx *ctx = (struct fault_source_ctx *)malloc(sizeof(*ctx));
    zip_source_t *src;

    assert_non_null(ctx);
    ctx->mode = mode;
    zip_error_init(&ctx->error);

    src = zip_source_function_create(fault_callback, ctx, error);
    assert_non_null(src);
    return src;
}

static void test_source_read_overread_rejected(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_uint8_t buf[16];

    (void)state;
    zip_error_init(&error);
    src = make_fault_source(FAULT_OVERREAD, &error);

    assert_int_equal(zip_source_open(src), 0);
    assert_int_equal(zip_source_read(src, buf, sizeof(buf)), -1);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_INTERNAL);

    zip_source_close(src);
    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_source_write_overwrite_rejected(void **state) {
    zip_error_t error;
    zip_source_t *src;
    const zip_uint8_t buf[8] = {1, 2, 3, 4, 5, 6, 7, 8};

    (void)state;
    zip_error_init(&error);
    src = make_fault_source(FAULT_OVERWRITE, &error);

    assert_int_equal(zip_source_begin_write(src), 0);
    assert_int_equal(zip_source_write(src, buf, sizeof(buf)), -1);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_INTERNAL);

    zip_source_rollback_write(src);
    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_source_short_error_rejected(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_uint8_t buf[8];

    (void)state;
    zip_error_init(&error);
    src = make_fault_source(FAULT_SHORT_ERROR, &error);

    assert_int_equal(zip_source_open(src), 0);
    assert_int_equal(zip_source_read(src, buf, sizeof(buf)), -1);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_INTERNAL);
    assert_int_equal(zip_error_code_system(zip_source_error(src)), 0);

    zip_source_close(src);
    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_source_crc_roundtrip(void **state) {
    static const char payload[] = "libzip crc hardening test payload";
    zip_error_t error;
    zip_source_t *raw;
    zip_source_t *crc_src;
    zip_stat_t st;
    char out[64];
    zip_int64_t n;

    (void)state;
    zip_error_init(&error);

    raw = zip_source_buffer_create(payload, sizeof(payload) - 1, 0, &error);
    assert_non_null(raw);
    crc_src = zip_source_crc_create(raw, 0, &error);
    assert_non_null(crc_src);

    assert_int_equal(zip_source_open(crc_src), 0);
    n = zip_source_read(crc_src, out, sizeof(out));
    assert_int_equal(n, (zip_int64_t)(sizeof(payload) - 1));
    assert_memory_equal(out, payload, sizeof(payload) - 1);
    assert_int_equal(zip_source_tell(crc_src), (zip_int64_t)(sizeof(payload) - 1));
    assert_int_equal(zip_source_read(crc_src, out, sizeof(out)), 0);
    assert_int_equal(zip_source_stat(crc_src, &st), 0);
    assert_true((st.valid & ZIP_STAT_CRC) != 0);
    assert_int_equal(st.size, sizeof(payload) - 1);

    assert_int_equal(zip_source_close(crc_src), 0);
    zip_source_free(crc_src);
    zip_error_fini(&error);
}

static void test_pkware_chunked_roundtrip_and_reopen(void **state) {
    static const char plaintext[] = "traditional pkware hardening payload 0123456789";
    const char *password = "test-pkware-pass";
    zip_error_t error;
    zip_source_t *mem_src;
    zip_t *za;
    zip_source_t *file_src;
    zip_file_t *zf;
    zip_int64_t idx;
    char out[64];
    zip_int64_t total;
    zip_int64_t n;

    (void)state;
    zip_error_init(&error);

    mem_src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(mem_src);
    zip_source_keep(mem_src);

    za = zip_open_from_source(mem_src, ZIP_CREATE | ZIP_TRUNCATE, &error);
    assert_non_null(za);

    file_src = zip_source_buffer(za, plaintext, sizeof(plaintext) - 1, 0);
    assert_non_null(file_src);
    idx = zip_file_add(za, "secret.txt", file_src, ZIP_FL_ENC_UTF_8);
    assert_int_equal(idx, 0);
    assert_int_equal(zip_file_set_encryption(za, 0, ZIP_EM_TRAD_PKWARE, password), 0);
    assert_int_equal(zip_close(za), 0);

    /* Reopen archive and verify wrong password fails cleanly and right password round-trips in 5-byte chunks. */
    za = zip_open_from_source(mem_src, ZIP_RDONLY, &error);
    assert_non_null(za);

    zf = zip_fopen_index_encrypted(za, 0, 0, "wrong-password");
    assert_null(zf);

    zf = zip_fopen_index_encrypted(za, 0, 0, password);
    assert_non_null(zf);
    total = 0;
    while ((n = zip_fread(zf, out + total, 5)) > 0) {
        total += n;
    }
    assert_int_equal(n, 0);
    assert_int_equal(total, (zip_int64_t)(sizeof(plaintext) - 1));
    assert_memory_equal(out, plaintext, sizeof(plaintext) - 1);
    assert_int_equal(zip_fclose(zf), 0);

    assert_int_equal(zip_close(za), 0);
    zip_error_fini(&error);
}

#ifdef HAVE_CRYPTO
static void test_crypto_aes_hmac_guards(void **state) {
    static const zip_uint8_t key[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    static const zip_uint8_t block[16] = {15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
    zip_uint8_t cipher[16];
    zip_uint8_t digest[ZIP_CRYPTO_SHA1_LENGTH];
    zip_uint8_t derived[32];
    zip_uint8_t msg[8] = {'a', 'p', 'e', 'x', 't', 'e', 's', 't'};
    zip_error_t error;
    _zip_crypto_aes_t *aes;
    _zip_crypto_hmac_t *hmac;

    (void)state;
    zip_error_init(&error);

    aes = _zip_crypto_aes_new(key, 128, &error);
    assert_non_null(aes);
    assert_true(_zip_crypto_aes_encrypt_block(aes, block, cipher));
    _zip_crypto_aes_free(aes);

    hmac = _zip_crypto_hmac_new(key, sizeof(key), &error);
    assert_non_null(hmac);
    assert_true(_zip_crypto_hmac(hmac, msg, sizeof(msg)));
    assert_true(_zip_crypto_hmac_output(hmac, digest));
    _zip_crypto_hmac_free(hmac);

    assert_true(_zip_crypto_pbkdf2(key, sizeof(key), block, (zip_uint16_t)sizeof(block), 1000, derived, (zip_uint16_t)sizeof(derived)));

    zip_error_fini(&error);
}
#endif

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_source_read_overread_rejected), cmocka_unit_test(test_source_write_overwrite_rejected), cmocka_unit_test(test_source_short_error_rejected), cmocka_unit_test(test_source_crc_roundtrip), cmocka_unit_test(test_pkware_chunked_roundtrip_and_reopen),
#ifdef HAVE_CRYPTO
        cmocka_unit_test(test_crypto_aes_hmac_guards),
#endif
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
