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
