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

#include "cmocka_utilities.h"
#include "shell/shell_int.h"

#include <string.h>

struct test_data {
    const char *name;
    const argument_type_t *type;
    const char *input;
    bool expect_ok;
    zip_uint64_t expect_value;
};

typedef struct test_data test_data_t;

/* clang-format off */
static test_data_t tests[] = {
    {"int64_empty", &argument_type_int64_instance, "", false, 0},
    {"uint64_empty", &argument_type_uint64_instance, "", false, 0},
    {"int64_overflow", &argument_type_int64_instance, "99999999999999999999999", false, 0},
    {"int64_underflow", &argument_type_int64_instance, "-99999999999999999999999", false, 0},
    {"uint64_overflow", &argument_type_uint64_instance, "99999999999999999999999", false, 0},
    {"uint64_negative", &argument_type_uint64_instance, "-1", false, 0},
    {"int64_min", &argument_type_int64_instance, "-9223372036854775808", true, (zip_uint64_t)INT64_MIN},
    {"uint64_max", &argument_type_uint64_instance, "18446744073709551615", true, UINT64_MAX},
    {"uint8_max", &argument_type_uint8_instance, "255", true, 255},
    {"uint8_overflow", &argument_type_uint8_instance, "256", false, 0},
    {"int64_hex", &argument_type_int64_instance, "0x10", true, 16},
};
/* clang-format on */

static const char *test_name(void *data) {
    return ((test_data_t *)data)->name;
}

static void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    argument_t out;
    error_message_t error_message = ERROR_MESSAGE_INIT;
    bool ok;

    memset(&out, 0, sizeof(out));
    ok = convert_argument(test->type, &out, test->input, &error_message);
    assert_int_equal(ok, test->expect_ok);
    if (test->expect_ok) {
        assert_int_equal(out.u64, test->expect_value);
    }
    error_message_fini(&error_message);
}

int main(void) {
    return run_test_table("shell_argument", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
