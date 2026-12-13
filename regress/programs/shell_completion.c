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
        {"b", "ba", "bb", NULL}
    },

    /* Boolean option with attached value: no completions, no crash. */
    {
        "boolean_option_with_attached_value",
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
        "option_argument_with_no_completion_function",
        "test --number=5",
        '\0',
        10,
        1,
        "--number=",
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
        assert_non_null(matches);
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
