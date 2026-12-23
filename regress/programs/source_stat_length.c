/*
  source_stat_length.c -- test that sources reject a too short buffer for ZIP_SOURCE_STAT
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

/* zip_source_stat() always passes the correct length, so call the handlers directly. */

struct test_data {
    const char *name;
    zip_source_t *(*create)(zip_t *za, zip_source_t *lower);
};
typedef struct test_data test_data_t;

static zip_source_t *create_compress(zip_t *za, zip_source_t *lower) {
    return zip_source_compress(za, lower, ZIP_CM_DEFLATE, 0);
}

static zip_source_t *create_crc(zip_t *za, zip_source_t *lower) {
    return zip_source_crc_create(lower, 0, &za->error);
}

static zip_source_t *create_file(zip_t *za, zip_source_t *lower) {
    zip_source_free(lower);
    return zip_source_file_create("nonexistent", 0, ZIP_LENGTH_TO_END, &za->error);
}

static zip_source_t *create_pkware_decode(zip_t *za, zip_source_t *lower) {
    return zip_source_pkware_decode(za, lower, ZIP_EM_TRAD_PKWARE, ZIP_CODEC_DECODE, "password");
}

static zip_source_t *create_pkware_encode(zip_t *za, zip_source_t *lower) {
    return zip_source_pkware_encode(za, lower, ZIP_EM_TRAD_PKWARE, ZIP_CODEC_ENCODE, "password");
}

static zip_source_t *create_window(zip_t *za, zip_source_t *lower) {
    return _zip_source_window_new(lower, 0, 1, NULL, 0, NULL, NULL, NULL, 0, true, &za->error);
}

#ifdef HAVE_CRYPTO
static zip_source_t *create_winzip_aes_decode(zip_t *za, zip_source_t *lower) {
    return zip_source_winzip_aes_decode(za, lower, ZIP_EM_AES_128, ZIP_CODEC_DECODE, "password");
}

static zip_source_t *create_winzip_aes_encode(zip_t *za, zip_source_t *lower) {
    return zip_source_winzip_aes_encode(za, lower, ZIP_EM_AES_128, ZIP_CODEC_ENCODE, "password");
}
#endif

static const test_data_t test_sources[] = {
    {"compress", create_compress},
    {"crc", create_crc},
    {"file", create_file},
    {"pkware_decode", create_pkware_decode},
    {"pkware_encode", create_pkware_encode},
    {"window", create_window},
#ifdef HAVE_CRYPTO
    {"winzip_aes_decode", create_winzip_aes_decode},
    {"winzip_aes_encode", create_winzip_aes_encode},
#endif
};

static const char *test_name(void *state) {
    return ((const test_data_t *)state)->name;
}

static void run_test(void **state) {
    static const zip_uint8_t data[32];
    const test_data_t *test = (const test_data_t *)*state;
    zip_error_t error;
    zip_source_t *archive, *lower, *source;
    zip_stat_t st, unchanged;
    zip_t *za;

    zip_error_init(&error);
    archive = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(archive);
    za = zip_open_from_source(archive, ZIP_TRUNCATE, &error);
    assert_non_null(za);
    lower = zip_source_buffer_create(data, sizeof(data), 0, &error);
    assert_non_null(lower);
    source = test->create(za, lower);
    assert_non_null(source);

    memset(&st, 0xff, sizeof(st));
    memset(&unchanged, 0xff, sizeof(unchanged));

    assert_int_equal(_zip_source_call(source, &st, sizeof(st) - 1, ZIP_SOURCE_STAT), -1);
    assert_int_equal(zip_error_code_zip(zip_source_error(source)), ZIP_ER_INVAL);
    assert_memory_equal(&st, &unchanged, sizeof(st));

    zip_source_free(source);
    zip_discard(za);
    zip_error_fini(&error);
}

int main(void) {
    return run_test_table("source_stat_length", run_test, test_name, (void *)test_sources, sizeof(test_sources[0]), sizeof(test_sources) / sizeof(test_sources[0]));
}
