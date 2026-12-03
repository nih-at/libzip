#include "cmocka_utilities.h"
#include "shell/shell_int.h"

#include <string.h>

#define MAX_COMPLETIONS 64

struct test_data {
    /* input */
    char *line;

    /* expected output */
    char open_quote;
    size_t last_word_length;
    int expect_matches;
    char *prefix;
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
        "t",
        '\0',
        1,
        1,
        NULL,
        {"test", NULL}
    },

    /* Complete all options. */
    {
        "test -",
        '\0',
        1,
        1,
        "-",
        {"-argument", "-long", "-longlong", "-number", "a", "l", "n", NULL}
    },

    /* Complete long option argument. */
    {
        "test --argument b",
        '\0',
        1,
        1,
        NULL,
        {"b", "ba", "bb", NULL}
    },

    /* Complete short option argument. */
    {
        "test -lab",
        '\0',
        4,
        1,
        "-la",
        {"b", "ba", "bb", NULL}
    },

    /* Complete long option argument given with '='. */
    {
        "test --argument=b",
        '\0',
        12,
        1,
        "--argument=",
        {"b", "ba", "bb", NULL}
    },

    /* Boolean option with attached value: no completions, no crash. */
    {
        "test --long=x",
        '\0',
        8,
        0,
        NULL,
        {NULL}
    },

    /* Option whose argument type has no completion function: empty
       completions instead of calling a NULL function pointer. */
    {
        "test --number=5",
        '\0',
        10,
        1,
        "--number=",
        {NULL}
    }
};

/* clang-format on */

void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    completions_t *completions;
    size_t last_word_length, n_matches;
    char open_quote;

    completions = complete(test->line, strlen(test->line), &last_word_length, &open_quote);

    if (!test->expect_matches) {
        assert_null(completions);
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

    completions_free(completions);
}

/* The matches array returned by completions_get_matches() must be
   NULL-terminated: callers (the editline completion wrapper and
   free_completions) iterate it until the NULL sentinel. Before the
   fix, the array held exactly n_matches entries, so iterating it
   read past the end of the allocation; for n_matches == 0 it read
   matches[0] of a zero-sized allocation. */

struct match_test_data {
    /* input */
    const char *line;

    /* expected matches */
    const char *matches[MAX_COMPLETIONS];
};

typedef struct match_test_data match_test_data_t;

/* clang-format off */
match_test_data_t match_tests[] = {
    /* No match: array must contain a NULL sentinel. */
    {
        "z",
        {NULL}
    },

    /* Single match: reading matches[1] must stay in bounds and find NULL. */
    {
        "t",
        {"test", NULL}
    },

    /* Multiple matches: iterating until NULL must not overrun. */
    {
        "",
        {"help", "test", NULL}
    }
};
/* clang-format on */

void run_match_test(void **state) {
    match_test_data_t *test = (match_test_data_t *)*state;
    completions_t *completions;
    char **matches;
    size_t last_word_length;
    char open_quote;

    completions = complete(test->line, strlen(test->line), &last_word_length, &open_quote);
    assert_non_null(completions);

    matches = completions_get_matches(completions);
    assert_non_null(matches);

    for (size_t i = 0; i < MAX_COMPLETIONS; i++) {
        assert_string_equal(matches[i], test->matches[i]);
        if (matches[i] == NULL) {
            break;
        }
    }

    free_completions(matches);
    completions_free(completions);
}

int main(void) {
    int result = run_test_table("shell_completion", run_test, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
    if (result != 0) {
        return result;
    }
    return run_test_table("shell_completion_matches", run_match_test, (void *)match_tests, sizeof(match_tests[0]), sizeof(match_tests) / sizeof(match_tests[0]));
}
