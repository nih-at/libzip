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

/* command.c, pulled in via complete.c, references the program's command table. */
command_t *commands[] = {NULL};
size_t n_commands = 0;

struct test_data {
    const char *name;
    const argument_type_t *type;
    const char *input;
    argument_t expected_value;
    char *error; /* NULL if no error */
};

typedef struct test_data test_data_t;

/* clang-format off */
static test_data_t tests[] = {
    {"int64_empty", &argument_type_int64_instance, "", {0}, "invalid integer value ''"},
    {"uint64_empty", &argument_type_uint64_instance, "", {0}, "invalid unsigned integer value ''"},
    {"int64_overflow", &argument_type_int64_instance, "99999999999999999999999", {0}, "invalid integer value '99999999999999999999999'"},
    {"int64_underflow", &argument_type_int64_instance, "-99999999999999999999999", {0}, "invalid integer value '-99999999999999999999999'"},
    {"uint64_overflow", &argument_type_uint64_instance, "99999999999999999999999", {0}, "invalid unsigned integer value '99999999999999999999999'"},
    {"uint64_negative", &argument_type_uint64_instance, "-1", {0}, "invalid unsigned integer value '-1'"},
    {"int64_min", &argument_type_int64_instance, "-9223372036854775808", {.i64 = INT64_MIN}, NULL},
    {"uint64_max", &argument_type_uint64_instance, "18446744073709551615", {.u64 = UINT64_MAX}, NULL},
    {"uint8_max", &argument_type_uint8_instance, "255", {.u8 = 255}, NULL},
    {"uint8_overflow", &argument_type_uint8_instance, "256", {0}, "value out of range for uint8: '256'"},
    {"int64_hex", &argument_type_int64_instance, "0x10", {.i64 = 16}, NULL},
    {"bool_true", &argument_type_bool_instance, "true", {.boolean = true}, NULL},
    {"bool_invalid", &argument_type_bool_instance, "maybe", {0}, "invalid bool 'maybe'"},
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
    if (test->error != NULL) {
        assert_false(ok);
        assert_string_equal(test->error, error_message_get(&error_message));
    }
    else {
        assert_true(ok);
        assert_memory_equal(&out, &test->expected_value, sizeof(out));
    }
    error_message_fini(&error_message);
}

int main(void) {
    return run_test_table("shell_argument", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
