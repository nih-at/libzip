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
#include "shell.h"
#include "shell/shell_int.h"

#include <string.h>

#define MAX_OPTIONS 64
#define MAX_ARGUMENTS 64

struct test_data {
    char *name;

    /* input */
    char *line;

    /* expected output */
    char *error; /* NULL if no error */
    option_t options[MAX_OPTIONS];
    size_t n_arguments;
    argument_t arguments[MAX_ARGUMENTS];
};

typedef struct test_data test_data_t;

/* clang-format off */

static option_definition_t test_command_options[] = {
    {'v', "value", "value", "option taking a value", argument_type_uint16}
};

static command_t test_command = {
    "test",
    NULL,
    test_command_options,
    sizeof(test_command_options) / sizeof(test_command_options[0]),
    NULL,
    0,
    NULL
};

command_t *commands[] = {
    &test_command
};
size_t n_commands = sizeof(commands) / sizeof(commands[0]);

test_data_t tests[] = {
    {
        "long_option_equal",
        "test --value=42",
        NULL,
        {
            {'v', {.u16 = 42}},
            {0}
        },
        0,
        {{0}}
    },
    {
        "long_option_missing",
        "test --=42",
        "missing option name in '--=42'",
        {{0}},
        0,
        {{0}}
    },
    {
        "long_option_separate_value",
        "test --value 42",
        NULL,
        {
            {'v', {.u16 = 42}},
            {0}
        },
        0,
        {{0}}
    },
    {
        "short_option_separate_value",
        "test -v 42",
        NULL,
        {
            {'v', {.u16 = 42}},
            {0}
        },
        0,
        {{0}}
    },
    {
        "short_option_attached_value",
        "test -v42",
        NULL,
        {
            {'v', {.u16 = 42}},
            {0}
        },
        0,
        {{0}}
    },
    {
        "long_option_prefix",
        "test --val=42",
        "unknown option: --val",
        {{0}},
        0,
        {{0}}
    },
};

/* clang-format on */

const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    words_t *words = words_new();
    invocation_t *invocation;
    error_message_t error_message = ERROR_MESSAGE_INIT;

    if (!words_parse(words, test->line, &error_message)) {
        assert_string_equal(NULL, error_message_get(&error_message));
        /* Should't be reached, as above should have failed on error */
        fail();
    }
    invocation = invocation_new(&test_command, NULL, (size_t)words->n_words, (char **)words->words, &error_message, NULL);
    words_free(words);

    if (test->error != NULL) {
        assert_null(invocation);
        assert_string_equal(test->error, error_message_get(&error_message));
    }
    else {
        size_t n_options = 0;
        for (size_t i = 0; i < MAX_OPTIONS && test->options[i].id != 0; i++) {
            n_options++;
        }
        assert_non_null(invocation);

        assert_int_equal(n_options, invocation->n_options);
        assert_int_equal(test->n_arguments, invocation->n_arguments);

        for (size_t i = 0; i < n_options; i++) {
            assert_int_equal(test->options[i].id, invocation->options[i].id);
            /* TODO: Handle other argument types. */
            assert_int_equal(test->options[i].value.u16, invocation->options[i].value.u16);
        }

        for (size_t i = 0; i < test->n_arguments; i++) {
            /* TODO: Handle other argument types. */
            assert_int_equal(test->arguments[i].u16, invocation->arguments[i].u16);
        }
    }

    error_message_fini(&error_message);
    invocation_free(invocation);
}

int main(void) {
    return run_test_table("shell_invocation", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
