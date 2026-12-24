/*
  open_source_lifecycle.c -- unit tests for zip_open_from_source, zip_discard, and cdir error reporting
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
#include <string.h>

#include "cmocka_utilities.h"
#include "zip.h"

static void test_open_from_source_preserves_open_source_on_nozip(void **state) {
    static const char not_a_zip[] = "not a zip archive";
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;
    char buf[32];

    (void)state;

    zip_error_init(&error);
    src = zip_source_buffer_create(not_a_zip, sizeof(not_a_zip) - 1, 0, &error);
    assert_non_null(src);
    assert_int_equal(zip_source_open(src), 0);

    za = zip_open_from_source(src, 0, &error);
    assert_null(za);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_NOZIP);

    /* Caller's open handle on src must remain open and usable. */
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_OK);
    assert_int_equal(zip_source_seek(src, 0, SEEK_SET), 0);
    assert_int_equal(zip_source_read(src, buf, sizeof(not_a_zip) - 1), (zip_int64_t)(sizeof(not_a_zip) - 1));
    assert_memory_equal(buf, not_a_zip, sizeof(not_a_zip) - 1);

    assert_int_equal(zip_source_close(src), 0);
    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_open_from_source_preserves_open_source_on_checkcons_duplicate(void **state) {
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;
    char magic[4];

    (void)state;

    zip_error_init(&error);
    src = zip_source_file_create(TEST_DATA_DIR "/filename_duplicate.zip", 0, -1, &error);
    assert_non_null(src);
    assert_int_equal(zip_source_open(src), 0);

    za = zip_open_from_source(src, ZIP_CHECKCONS, &error);
    assert_null(za);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_EXISTS);

    /* Caller's open file handle on src must not be closed by the failed open. */
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_OK);
    assert_int_equal(zip_source_seek(src, 0, SEEK_SET), 0);
    assert_int_equal(zip_source_read(src, magic, sizeof(magic)), (zip_int64_t)sizeof(magic));
    assert_memory_equal(magic, "PK\x03\x04", 4);

    assert_int_equal(zip_source_close(src), 0);
    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_open_from_source_unopened_failure_preserves_source_error(void **state) {
    static const char not_a_zip[] = "not a zip archive";
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;

    (void)state;

    zip_error_init(&error);
    src = zip_source_buffer_create(not_a_zip, sizeof(not_a_zip) - 1, 0, &error);
    assert_non_null(src);

    za = zip_open_from_source(src, 0, &error);
    assert_null(za);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_NOZIP);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_OK);

    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_close_and_discard_kept_sources_preserve_source_error(void **state) {
    static const char payload[] = "hello";
    zip_error_t error;
    zip_source_t *src;
    zip_source_t *entry_src;
    zip_t *za;

    (void)state;

    /* Kept memory-buffer source closed via zip_close() must not have src->error clobbered. */
    zip_error_init(&error);
    src = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_CREATE | ZIP_TRUNCATE, &error);
    assert_non_null(za);
    entry_src = zip_source_buffer(za, payload, sizeof(payload) - 1, 0);
    assert_non_null(entry_src);
    assert_int_equal(zip_file_add(za, "a.txt", entry_src, 0), 0);
    assert_int_equal(zip_close(za), 0);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_OK);

    zip_source_free(src);
    zip_error_fini(&error);

    /* Unopened non-existent file source discarded via zip_discard() must keep its ENOENT stat error rather than clobbering it with ZIP_ER_INVAL. */
    zip_error_init(&error);
    src = zip_source_file_create(TEST_DATA_DIR "/does-not-exist-libzip-test.zip", 0, -1, &error);
    assert_non_null(src);
    zip_source_keep(src);

    za = zip_open_from_source(src, ZIP_CREATE, &error);
    assert_non_null(za);
    zip_discard(za);
    assert_int_equal(zip_error_code_zip(zip_source_error(src)), ZIP_ER_READ);
    assert_int_equal(zip_error_code_system(zip_source_error(src)), ENOENT);

    zip_source_free(src);
    zip_error_fini(&error);
}

static void test_open_duplicate_names_clears_archive_error(void **state) {
    zip_t *za;
    int ze = 0;

    (void)state;

    za = zip_open(TEST_DATA_DIR "/filename_duplicate.zip", 0, &ze);
    assert_non_null(za);
    assert_int_equal(zip_error_code_zip(zip_get_error(za)), ZIP_ER_OK);
    zip_discard(za);
}

static void test_cdir_variable_size_overflow_reports_entry_index_zero(void **state) {
    /*
     * Minimal archive larger than CDBUFSIZE (65578 bytes) so _zip_read_cdir()
     * reads the central directory directly from za->src rather than cd_buffer.
     * Entry 0 has a 1-byte name and 20-byte comment (67 bytes total), while the
     * EOCD declares cd->size = 46 so entry 0 overflows left.
     */
    /* clang-format off */
    static const zip_uint8_t prefix_and_cdir[103] = {
        /* Local header (30 bytes) + name "a" (1 byte) + payload "hello" (5 bytes) = 36 bytes */
        0x50, 0x4b, 0x03, 0x04, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x00, 0x86, 0xa6,
        0x10, 0x36, 0x05, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x61, 0x68,
        0x65, 0x6c, 0x6c, 0x6f,
        /* Central directory entry 0 (46 bytes) + name "a" (1 byte) + 20-byte comment = 67 bytes */
        0x50, 0x4b, 0x01, 0x02, 0x14, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0x00,
        0x86, 0xa6, 0x10, 0x36, 0x05, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x61, 0x58,
        0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58,
        0x58, 0x58, 0x58
    };
    static const zip_uint8_t zero_pad[65600] = {0};
    static const zip_uint8_t eocd[22] = {
        /* EOCD: 1 entry, cd->size = 46 (0x2e), cd->offset = 36 (0x24) */
        0x50, 0x4b, 0x05, 0x06, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x2e, 0x00, 0x00, 0x00,
        0x24, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    /* clang-format on */
    zip_buffer_fragment_t fragments[3];
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;

    (void)state;

    fragments[0].data = (zip_uint8_t *)prefix_and_cdir;
    fragments[0].length = sizeof(prefix_and_cdir);
    fragments[1].data = (zip_uint8_t *)zero_pad;
    fragments[1].length = sizeof(zero_pad);
    fragments[2].data = (zip_uint8_t *)eocd;
    fragments[2].length = sizeof(eocd);

    zip_error_init(&error);
    src = zip_source_buffer_fragment_create(fragments, 3, 0, &error);
    assert_non_null(src);

    za = zip_open_from_source(src, 0, &error);
    assert_null(za);
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INCONS);
    assert_string_equal(zip_error_strerror(&error), "Zip archive inconsistent: entry 0: variable size fields overflow header");

    zip_source_free(src);
    zip_error_fini(&error);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_open_from_source_preserves_open_source_on_nozip), cmocka_unit_test(test_open_from_source_preserves_open_source_on_checkcons_duplicate), cmocka_unit_test(test_open_from_source_unopened_failure_preserves_source_error), cmocka_unit_test(test_close_and_discard_kept_sources_preserve_source_error), cmocka_unit_test(test_open_duplicate_names_clears_archive_error), cmocka_unit_test(test_cdir_variable_size_overflow_reports_entry_index_zero),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
