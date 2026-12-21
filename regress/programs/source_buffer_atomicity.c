/*
  source_buffer_atomicity.c -- verify failed writes are atomic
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

#include <zip.h>

#include "cmocka_utilities.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* This is intentionally a test-only allocation hook. */
void *__real_malloc(size_t size);
static unsigned fail_at;
static unsigned allocations;

void *__wrap_malloc(size_t size) {
    if (fail_at != 0 && ++allocations == fail_at) {
        return NULL;
    }
    return __real_malloc(size);
}

struct test_data {
    unsigned failure;
    int freep;
    bool retry;
};

static void test_failed_write(void **state) {
    const struct test_data *test = *state;
    unsigned failure = test->failure;
    int freep = test->freep;
    bool retry = test->retry;
    unsigned char original[111], expected[111], overwrite[100], actual[111];
    const size_t sizes[] = {21, 37, 53};
    zip_buffer_fragment_t fragments[3];
    size_t i, position = 0;
    zip_error_t error;
    zip_source_t *source;
    zip_int64_t written;

    for (i = 0; i < sizeof(original); i++) {
        original[i] = (unsigned char)(i + 1);
    }
    memcpy(expected, original, sizeof(expected));
    memset(overwrite, 'x', sizeof(overwrite));
    expected[5] = 'A';

    for (i = 0; i < 3; i++) {
        fragments[i].data = malloc(sizes[i]);
        assert_true(fragments[i].data != NULL);
        fragments[i].length = sizes[i];
        memcpy(fragments[i].data, original + position, sizes[i]);
        position += sizes[i];
    }

    zip_error_init(&error);
    source = zip_source_buffer_fragment_create(fragments, 3, freep, &error);
    assert_true(source != NULL);
    assert_true(zip_source_begin_write_cloning(source, sizeof(original)) == 0);

    /* Preserve an earlier successful edit if a later edit cannot be allocated. */
    assert_true(zip_source_seek_write(source, 5, SEEK_SET) == 0);
    assert_true(zip_source_write(source, "A", 1) == 1);
    assert_true(zip_source_seek_write(source, 10, SEEK_SET) == 0);

    allocations = 0;
    fail_at = failure;
    written = zip_source_write(source, overwrite, sizeof(overwrite));
    fail_at = 0;

    if (failure != 0) {
        assert_true(written == -1);
        assert_true(zip_error_code_zip(zip_source_error(source)) == ZIP_ER_MEMORY);
        assert_true(zip_source_tell_write(source) == 10);
        if (retry) {
            /* A shorter retry must not retain any of the failed write. */
            assert_true(zip_source_write(source, "B", 1) == 1);
            assert_true(zip_source_tell_write(source) == 11);
            expected[10] = 'B';
        }
    }
    else {
        assert_true(written == (zip_int64_t)sizeof(overwrite));
        memcpy(expected + 10, overwrite, sizeof(overwrite));
    }

    assert_true(zip_source_commit_write(source) == 0);
    assert_true(zip_source_open(source) == 0);
    assert_true(zip_source_read(source, actual, sizeof(actual)) == (zip_int64_t)sizeof(actual));
    assert_true(zip_source_close(source) == 0);
    zip_source_free(source);
    if (!freep) {
        for (i = 0; i < 3; i++) {
            free(fragments[i].data);
        }
    }
    zip_error_fini(&error);
    assert_memory_equal(actual, expected, sizeof(actual));
}

int main(void) {
    struct test_data cases[] = {
        {0, 0, false}, {1, 0, false}, {1, 0, true}, {2, 0, false}, {2, 0, true}, {0, 1, false}, {1, 1, false}, {1, 1, true}, {2, 1, false}, {2, 1, true},
    };

    return run_test_table("source_buffer_atomicity", test_failed_write, NULL, cases, sizeof(cases[0]), sizeof(cases) / sizeof(cases[0]));
}
