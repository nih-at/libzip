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

/* A long option with an empty name ('--=value') must be rejected as an
   unknown option. Before the fix, command_find_long_option() matched the
   first option in the table for a zero-length name (strncmp with length 0
   always succeeds), so '--=value' silently applied that option. */

/* clang-format off */
static option_definition_t value_command_options[] = {
    {'v', "value", "value", "option taking a value", argument_type_uint16}
};

static command_t value_command = {
    "value_command",
    NULL,
    value_command_options,
    sizeof(value_command_options) / sizeof(value_command_options[0]),
    NULL,
    0,
    NULL
};
/* clang-format on */

static void check_invocation(int argc, const char *argv[], bool expect_success, const char *expected_error) {
    error_message_t error_message = ERROR_MESSAGE_INIT;
    invocation_t *invocation = invocation_new(&value_command, NULL, (size_t)argc, (char **)argv, &error_message, NULL);

    if (expect_success) {
        assert_non_null(invocation);
    }
    else {
        assert_null(invocation);
        assert_string_equal(error_message_get(&error_message), expected_error);
    }
    error_message_fini(&error_message);
    invocation_free(invocation);
}

/* clang-format off */
struct empty_option_test_data {
    /* input */
    const char *argv[3];

    /* expected result */
    bool expect_success;
    const char *expected_error;
};

typedef struct empty_option_test_data empty_option_test_data_t;

empty_option_test_data_t empty_option_tests[] = {
    /* '--=value' with an empty long option name must be an unknown option
       instead of silently applying the first option in the table. */
    {
        {"value_command", "--=42", NULL},
        false,
        "unknown option: --"
    },

    /* Same for an empty value. */
    {
        {"value_command", "--=", NULL},
        false,
        "unknown option: --"
    },

    /* A real long option must still be accepted. */
    {
        {"value_command", "--value=42", NULL},
        true,
        NULL
    }
};
/* clang-format on */

void run_empty_option_test(void **state) {
    empty_option_test_data_t *test = (empty_option_test_data_t *)*state;

    check_invocation(2, test->argv, test->expect_success, test->expected_error);
}

int main(void) {
    int result = run_test_table("shell_completion", run_test, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
    if (result != 0) {
        return result;
    }
    return run_test_table("shell_completion_empty_option", run_empty_option_test, (void *)empty_option_tests, sizeof(empty_option_tests[0]), sizeof(empty_option_tests) / sizeof(empty_option_tests[0]));
}
