/*
  close_retry.c -- test archive state after failed zip_close()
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

static zip_int64_t fail_read_callback(void *userdata, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    zip_error_t *err = (zip_error_t *)userdata;

    (void)data;
    (void)len;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
    case ZIP_SOURCE_CLOSE:
        return 0;

    case ZIP_SOURCE_READ:
        zip_error_set(err, ZIP_ER_READ, EIO);
        return -1;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st = (zip_stat_t *)data;
        if (len < sizeof(*st)) {
            zip_error_set(err, ZIP_ER_INVAL, 0);
            return -1;
        }
        zip_stat_init(st);
        st->size = 10;
        st->valid = ZIP_STAT_SIZE;
        return sizeof(*st);
    }

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(err, data, len);

    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_CLOSE, ZIP_SOURCE_STAT, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, -1);

    case ZIP_SOURCE_FREE:
        zip_error_fini(err);
        free(err);
        return 0;

    default:
        zip_error_set(err, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

static zip_source_t *create_failing_source(zip_t *za) {
    zip_error_t *err = (zip_error_t *)malloc(sizeof(*err));
    assert_non_null(err);
    zip_error_init(err);
    return zip_source_function(za, fail_read_callback, err);
}

static void assert_entry_contents(zip_t *za, const char *name, const char *expected, size_t expected_len) {
    zip_file_t *zf;
    char *buf;
    zip_int64_t n;

    zf = zip_fopen(za, name, 0);
    assert_non_null(zf);

    buf = (char *)malloc(expected_len + 1);
    assert_non_null(buf);

    n = zip_fread(zf, buf, expected_len + 1);
    assert_int_equal(n, (zip_int64_t)expected_len);
    assert_memory_equal(buf, expected, expected_len);
    assert_int_equal(zip_fclose(zf), 0);

    free(buf);
}

static void test_retry_cloning_preserves_offsets(void **state) {
    zip_error_t err;
    zip_source_t *tmp_src;
    zip_source_t *buf_src;
    zip_t *za;
    zip_stat_t zst;
    unsigned char *raw;
    char da[500];
    char db[500];
    char dc[500];
    const char *dd = "NEW_GOOD_ENTRY";

    (void)state;
    zip_error_init(&err);

    memset(da, 'A', sizeof(da));
    memset(db, 'B', sizeof(db));
    memset(dc, 'C', sizeof(dc));

    tmp_src = zip_source_buffer_create(NULL, 0, 0, &err);
    assert_non_null(tmp_src);
    zip_source_keep(tmp_src);

    za = zip_open_from_source(tmp_src, ZIP_CREATE | ZIP_TRUNCATE, &err);
    assert_non_null(za);
    assert_int_equal(zip_file_add(za, "a.txt", zip_source_buffer(za, da, sizeof(da), 0), 0), 0);
    assert_int_equal(zip_set_file_compression(za, 0, ZIP_CM_STORE, 0), 0);
    assert_int_equal(zip_file_add(za, "b.txt", zip_source_buffer(za, db, sizeof(db), 0), 0), 1);
    assert_int_equal(zip_set_file_compression(za, 1, ZIP_CM_STORE, 0), 0);
    assert_int_equal(zip_file_add(za, "c.txt", zip_source_buffer(za, dc, sizeof(dc), 0), 0), 2);
    assert_int_equal(zip_set_file_compression(za, 2, ZIP_CM_STORE, 0), 0);
    assert_int_equal(zip_close(za), 0);

    /* Load the serialized archive into an exact-sized buffer so cloning is used on retry. */
    assert_int_equal(zip_source_stat(tmp_src, &zst), 0);
    raw = (unsigned char *)malloc((size_t)zst.size);
    assert_non_null(raw);
    assert_int_equal(zip_source_open(tmp_src), 0);
    assert_int_equal(zip_source_read(tmp_src, raw, zst.size), (zip_int64_t)zst.size);
    assert_int_equal(zip_source_close(tmp_src), 0);
    zip_source_free(tmp_src);

    buf_src = zip_source_buffer_create(raw, zst.size, 1, &err);
    assert_non_null(buf_src);
    zip_source_keep(buf_src);

    za = zip_open_from_source(buf_src, 0, &err);
    assert_non_null(za);

    /* Deleting entry 0 disables cloning on the first close; bad.txt makes zip_close() fail. */
    assert_int_equal(zip_delete(za, 0), 0);
    assert_int_equal(zip_file_add(za, "bad.txt", create_failing_source(za), 0), 3);
    assert_int_equal(zip_close(za), -1);

    /* Recover by restoring entry 0, deleting bad.txt, and adding a valid file. */
    assert_int_equal(zip_unchange(za, 0), 0);
    assert_int_equal(zip_delete(za, 3), 0);
    assert_int_equal(zip_file_add(za, "good.txt", zip_source_buffer(za, dd, strlen(dd), 0), 0), 4);
    assert_int_equal(zip_close(za), 0);

    /* Reopen with ZIP_CHECKCONS and verify all entries. */
    zip_source_keep(buf_src);
    za = zip_open_from_source(buf_src, ZIP_CHECKCONS, &err);
    if (za == NULL) {
        zip_source_free(buf_src);
        zip_source_free(buf_src);
        zip_error_fini(&err);
        fail_msg("reopen with ZIP_CHECKCONS failed after retry");
    }

    assert_entry_contents(za, "a.txt", da, sizeof(da));
    assert_entry_contents(za, "b.txt", db, sizeof(db));
    assert_entry_contents(za, "c.txt", dc, sizeof(dc));
    assert_entry_contents(za, "good.txt", dd, strlen(dd));

    zip_discard(za);
    zip_source_free(buf_src);
    zip_error_fini(&err);
}

static void test_failed_close_preserves_stat(void **state) {
    zip_error_t err;
    zip_source_t *buf_src;
    zip_t *za;
    zip_stat_t st_before;
    zip_stat_t st_after;
    char payload[1000];

    (void)state;
    zip_error_init(&err);
    memset(payload, 'X', sizeof(payload));

    buf_src = zip_source_buffer_create(NULL, 0, 0, &err);
    assert_non_null(buf_src);
    zip_source_keep(buf_src);

    za = zip_open_from_source(buf_src, ZIP_CREATE | ZIP_TRUNCATE, &err);
    assert_non_null(za);
    assert_int_equal(zip_file_add(za, "file0.txt", zip_source_buffer(za, payload, sizeof(payload), 0), 0), 0);
    assert_int_equal(zip_set_file_compression(za, 0, ZIP_CM_STORE, 0), 0);
    assert_int_equal(zip_close(za), 0);

    zip_source_keep(buf_src);
    za = zip_open_from_source(buf_src, 0, &err);
    assert_non_null(za);

    assert_int_equal(zip_set_file_compression(za, 0, ZIP_CM_DEFLATE, 9), 0);
    assert_int_equal(zip_stat_index(za, 0, 0, &st_before), 0);
    assert_int_equal(zip_file_add(za, "bad.txt", create_failing_source(za), 0), 1);
    assert_int_equal(zip_close(za), -1);

    assert_int_equal(zip_stat_index(za, 0, 0, &st_after), 0);
    assert_int_equal(st_after.valid & ZIP_STAT_COMP_SIZE, st_before.valid & ZIP_STAT_COMP_SIZE);
    assert_int_equal(st_after.comp_size, st_before.comp_size);
    assert_int_equal(st_after.comp_method, st_before.comp_method);

    zip_discard(za);
    zip_source_free(buf_src);
    zip_error_fini(&err);
}

static void test_retry_after_torrentzip_failure(void **state) {
    zip_error_t err;
    zip_source_t *buf_src;
    zip_t *za;
    zip_stat_t st;
    char payload[1000];

    (void)state;
    zip_error_init(&err);
    memset(payload, 'A', sizeof(payload));

    /* A 64 KiB write-buffer fragment makes waste > offset, exercising the non-cloning copy path. */
    buf_src = zip_source_buffer_create(NULL, 0, 0, &err);
    assert_non_null(buf_src);
    zip_source_keep(buf_src);

    za = zip_open_from_source(buf_src, ZIP_CREATE | ZIP_TRUNCATE, &err);
    assert_non_null(za);
    assert_int_equal(zip_file_add(za, "stored.txt", zip_source_buffer(za, payload, sizeof(payload), 0), 0), 0);
    assert_int_equal(zip_set_file_compression(za, 0, ZIP_CM_STORE, 0), 0);
    assert_int_equal(zip_close(za), 0);

    zip_source_keep(buf_src);
    za = zip_open_from_source(buf_src, 0, &err);
    assert_non_null(za);
    assert_int_equal(zip_set_archive_flag(za, ZIP_AFL_WANT_TORRENTZIP, 1), 0);
    assert_int_equal(zip_file_add(za, "z_bad.txt", create_failing_source(za), 0), 1);
    assert_int_equal(zip_close(za), -1);

    assert_int_equal(zip_set_archive_flag(za, ZIP_AFL_WANT_TORRENTZIP, 0), 0);
    assert_int_equal(zip_delete(za, 1), 0);
    assert_int_equal(zip_set_archive_comment(za, "updated", 7), 0);
    assert_int_equal(zip_close(za), 0);

    zip_source_keep(buf_src);
    za = zip_open_from_source(buf_src, ZIP_CHECKCONS, &err);
    if (za == NULL) {
        zip_source_free(buf_src);
        zip_source_free(buf_src);
        zip_error_fini(&err);
        fail_msg("reopen with ZIP_CHECKCONS failed after torrentzip rollback retry");
    }

    assert_int_equal(zip_stat_index(za, 0, 0, &st), 0);
    assert_int_equal(st.comp_method, ZIP_CM_STORE);
    assert_int_equal(st.size, sizeof(payload));
    assert_int_equal(st.comp_size, sizeof(payload));
    assert_entry_contents(za, "stored.txt", payload, sizeof(payload));

    zip_discard(za);
    zip_source_free(buf_src);
    zip_error_fini(&err);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_retry_cloning_preserves_offsets),
        cmocka_unit_test(test_failed_close_preserves_stat),
        cmocka_unit_test(test_retry_after_torrentzip_failure),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
