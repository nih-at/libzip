/*
  compat_getline.c -- test the getline() replacement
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

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"

#include "compat/src_compat.h"

#define MAX_LINES 3
#define TEMP_FILE_NAME "compat_getline.tmp"

struct test_data {
    const char *name;
    size_t n_lines;
    size_t line_lengths[MAX_LINES]; /* without the newline */
    bool final_newline;
};

typedef struct test_data test_data_t;

/* The replacement starts with a 128 byte buffer and grows it in 128 byte steps, so lines of
   127 and 128 characters are the interesting boundaries. */

/* clang-format off */

static test_data_t tests[] = {
    {"empty_file", 0, {0, 0, 0}, false},
    {"empty_line", 1, {0, 0, 0}, true},
    {"short_line", 1, {5, 0, 0}, true},
    {"no_newline_at_end", 1, {5, 0, 0}, false},
    {"fills_initial_buffer", 1, {127, 0, 0}, true},
    {"fills_initial_buffer_without_newline", 1, {128, 0, 0}, false},
    {"one_past_initial_buffer", 1, {128, 0, 0}, true},
    {"many_grows", 1, {5000, 0, 0}, true},
    {"reused_buffer", 3, {200, 5, 1000}, true}
};

/* clang-format on */

static const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;

    return test->name;
}

static char *make_content(test_data_t *test, size_t *content_length) {
    size_t length = 0;
    size_t i, j;
    char *content;
    char *p;

    for (i = 0; i < test->n_lines; i++) {
        length += test->line_lengths[i] + 1;
    }
    if (test->n_lines > 0 && !test->final_newline) {
        length -= 1;
    }

    if ((content = (char *)malloc(length + 1)) == NULL) {
        return NULL;
    }

    p = content;
    for (i = 0; i < test->n_lines; i++) {
        for (j = 0; j < test->line_lengths[i]; j++) {
            *(p++) = (char)('a' + i);
        }
        if (i + 1 < test->n_lines || test->final_newline) {
            *(p++) = '\n';
        }
    }
    *p = '\0';

    *content_length = length;
    return content;
}

static void run_test_getline(void **state) {
    test_data_t *test = (test_data_t *)*state;
    char *content;
    size_t content_length;
    const char *expected;
    FILE *f;
    char *line = NULL;
    size_t capacity = 0;

    content = make_content(test, &content_length);
    assert_non_null(content);

    assert_non_null((f = fopen(TEMP_FILE_NAME, "wb")));
    assert_int_equal(fwrite(content, 1, content_length, f), content_length);
    assert_int_equal(fclose(f), 0);

    assert_non_null((f = fopen(TEMP_FILE_NAME, "rb")));

    expected = content;
    while (*expected != '\0') {
        const char *newline = strchr(expected, '\n');
        size_t expected_length = newline == NULL ? strlen(expected) : (size_t)(newline - expected) + 1;

        assert_int_equal(getline(&line, &capacity, f), expected_length);
        assert_non_null(line);
        /* The returned line must be NUL terminated and hold exactly the characters that were read. */
        assert_int_equal(strlen(line), expected_length);
        assert_memory_equal(line, expected, expected_length);
        assert_true(capacity > expected_length);

        expected += expected_length;
    }

    assert_int_equal(getline(&line, &capacity, f), -1);

    free(line);
    fclose(f);
    free(content);
    (void)remove(TEMP_FILE_NAME);
}

int main(void) {
    return run_test_table("compat_getline", run_test_getline, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
