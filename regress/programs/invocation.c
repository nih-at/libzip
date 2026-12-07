#include "cmocka_utilities.h"
#include "shell/shell_int.h"

#include <string.h>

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
    return run_test_table("invocation", run_empty_option_test, (void *)empty_option_tests, sizeof(empty_option_tests[0]), sizeof(empty_option_tests) / sizeof(empty_option_tests[0]));
}
