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

#define MAX_COMPLETIONS 64

struct test_data {
    char *name;

    /* input */
    char *line;

    /* expected output */
    char open_quote;
    size_t last_word_length;
    int expect_matches;
    char *prefix;
    const char *insertion;
    char *completions[MAX_COMPLETIONS];
};

typedef struct test_data test_data_t;

/* clang-format off */

static argument_type_enum_entry_t my_enum[] = {
    {"a", {false}},
    {"b", {false}},
    {"ba", {false}},
    {"bb", {false}},
    {NULL, {0}}
};

const argument_type_t argument_type_my_enum_instance = ARGUMENT_TYPE_ENUM("compression_method", my_enum);
#define argument_type_my_enum &argument_type_my_enum_instance


option_definition_t test_options[] = {
    {256, "longlong", NULL, NULL, NULL},
    {'l', "long", NULL, NULL, NULL},
    {'a', "argument", NULL, NULL, argument_type_my_enum},
    {'n', "number", NULL, NULL, argument_type_uint16}
};

command_t help_command = {
    "help",
    NULL,
    NULL,
    0,
    NULL,
    0,
    NULL
};
command_t test_command = {
    "test",
    NULL,
    test_options,
    sizeof(test_options) / sizeof(test_options[0]),
    NULL,
    0,
    NULL
};

command_t *commands[] = {
    &help_command,
    &test_command
};

size_t n_commands = sizeof(commands) / sizeof(commands[0]);



test_data_t tests[] = {
    /* Complete command names. */
    {
        "command",
        "t",
        '\0',
        1,
        1,
        NULL,
        "est",
        {"test", NULL}
    },

    /* Complete all options. */
    {
        "options",
        "test -",
        '\0',
        1,
        1,
        "-",
        NULL,
        {"-argument", "-long", "-longlong", "-number", "a", "l", "n", NULL}
    },

    /* Complete long option argument. */
    {
        "long_option_argument",
        "test --argument b",
        '\0',
        1,
        1,
        NULL,
        NULL,
        {"b", "ba", "bb", NULL}
    },

    /* Complete short option argument. */
    {
        "short_option_argument",
        "test -lab",
        '\0',
        4,
        1,
        "-la",
        NULL,
        {"b", "ba", "bb", NULL}
    },

    /* Complete long option argument given with '='. */
    {
        "long_option_argument_with_equal",
        "test --argument=b",
        '\0',
        12,
        1,
        "--argument=",
        NULL,
        {"b", "ba", "bb", NULL}
    },

    /* Complete long option name. */
    {
        "long_option",
        "test --arg",
        '\0',
        5,
        1,
        "--",
        "ument",
        {"argument", NULL}
    },

    /* Complete common prefix of multiple long option names. */
    {
        "long_options_common_prefix",
        "test --lo",
        '\0',
        4,
        1,
        "--",
        "ng",
        {"long", "longlong", NULL}
    },

    /* Boolean option with attached value: no completions, no crash. */
    {
        "boolean_option_with_attached_value",
        "test --long=x",
        '\0',
        8,
        0,
        NULL,
        NULL,
        {NULL}
    },

    /* Option whose argument type has no completion function: empty
       completions instead of calling a NULL function pointer. */
    {
        "option_argument_with_no_completion_function",
        "test --number=5",
        '\0',
        10,
        1,
        "--number=",
        NULL,
        {NULL}
    }
};

/* clang-format on */

const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    completions_t *completions;
    char **matches;
    size_t last_word_length, n_matches;
    char open_quote;

    completions = complete(test->line, strlen(test->line), &last_word_length, &open_quote);

    if (!test->expect_matches) {
        assert_null(completions);
        matches = completions_get_matches(completions);
        free_completions(matches);
        assert_null(matches);
        return;
    }
    assert_non_null(completions);
    completions_sort(completions);
    assert_int_equal(open_quote, test->open_quote);
    assert_int_equal(last_word_length, test->last_word_length);
    assert_string_equal(completions->prefix, test->prefix);

    /* Count expected matches. */
    for (n_matches = 0; n_matches < MAX_COMPLETIONS && test->completions[n_matches] != NULL; n_matches++) {
    }

    assert_int_equal(n_matches, completions->n_matches);
    for (size_t i = 0; i < n_matches; i++) {
        assert_string_equal(completions->matches[i], test->completions[i]);
    }

    matches = completions_get_matches(completions);
    if (n_matches == 0) {
        free_completions(matches);
        assert_null(matches);
    }
    else {
        const char *insertion;
        size_t insertion_length = 0;

        assert_non_null(matches);
        insertion = completions_get_insertion(matches, test->last_word_length, &insertion_length);
        assert_string_equal(insertion, test->insertion);
        if (test->insertion != NULL) {
            assert_int_equal(insertion_length, strlen(test->insertion));
        }
        for (size_t i = 0; i < n_matches; i++) {
            assert_non_null(matches[i]);
        }
        assert_null(matches[n_matches]);
        free_completions(matches);
    }

    completions_free(completions);
}

int main(void) {
    return run_test_table("shell_completion", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
