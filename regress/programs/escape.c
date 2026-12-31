/*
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

#include "escape.h"

#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"

struct test_data {
    const char *name;
    const char *input;
    size_t length;
    const char *keep;
    const char *expected;
};

typedef struct test_data test_data_t;

#define INPUT(s) (s), sizeof(s) - 1

/* clang-format off */
static test_data_t tests[] = {
    {"empty", INPUT(""), NULL, ""},
    {"unchanged", INPUT("dir\\a b~\xc3\xa4\xe2\x82\xac"), NULL, "dir\\a b~\xc3\xa4\xe2\x82\xac"},
    {"escape_sequence", INPUT("a\x1b[2Kb"), NULL, "a\\x1b[2Kb"},
    {"line_breaks", INPUT("a\r\nb"), NULL, "a\\x0d\\x0ab"},
    {"first_and_last", INPUT("\x01\x1f\x7f"), NULL, "\\x01\\x1f\\x7f"},
    {"nul", INPUT("a\0b"), "\n", "a\\x00b"},
    {"c1", INPUT("\xc2\x80\xc2\x9b\xc2\x9f"), NULL, "\\xc2\\x80\\xc2\\x9b\\xc2\\x9f"},
    {"after_c1", INPUT("\xc2\xa0"), NULL, "\xc2\xa0"},
    {"c1_continuation_byte_in_other_character", INPUT("\xc3\x9b\xe2\x82\x9b"), NULL, "\xc3\x9b\xe2\x82\x9b"},
    {"truncated", "\xc2\x9b", 1, NULL, "\xc2"},
    {"keep", INPUT("a\n\tb\x1b\r"), "\n\t", "a\n\tb\\x1b\\x0d"}
};
/* clang-format on */

static const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

static void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    char *escaped = escape_control_characters(test->input, test->length, test->keep);

    assert_string_equal(escaped, test->expected);
    free(escaped);
}

int main(void) {
    return run_test_table("escape", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
