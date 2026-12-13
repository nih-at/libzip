#include "cmocka_utilities.h"
#include "shell/shell_int.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORDS 8

struct test_data {
    const char *name;
    const char *input;
    size_t parse_length; /* SIZE_MAX means the full input string */
    bool exact_buffer;
    bool expect_ok;
    const char *error;
    const char *words[MAX_WORDS];
};

typedef struct test_data test_data_t;

/* clang-format off */

static test_data_t tests[] = {
    {
        "non_nul_terminated_plain",
        "test",
        SIZE_MAX,
        true,
        true,
        NULL,
        {"test", NULL}
    },
    {
        "empty_slice",
        "test",
        0,
        true,
        true,
        NULL,
        {"", NULL}
    },
    {
        "non_nul_terminated_trailing_escape",
        "a\\",
        SIZE_MAX,
        true,
        false,
        "unexpected end of line after escape character",
        {NULL}
    },
    {
        "mid_line_escape_at_end",
        "test \\n",
        6,
        false,
        false,
        "unexpected end of line after escape character",
        {NULL}
    },
    {
        "non_nul_terminated_valid_escape",
        "a\\n",
        SIZE_MAX,
        true,
        true,
        NULL,
        {"a\n", NULL}
    }
};

/* clang-format on */

static const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

static void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;
    words_t *words = words_new();
    error_message_t error_message = ERROR_MESSAGE_INIT;
    char *buf = NULL;
    const char *line = test->input;
    size_t parse_length = test->parse_length == SIZE_MAX ? strlen(test->input) : test->parse_length;
    bool ok;

    assert_non_null(words);

    if (test->exact_buffer) {
        buf = (char *)malloc(parse_length > 0 ? parse_length : 1);
        assert_non_null(buf);
        if (parse_length > 0) {
            memcpy(buf, test->input, parse_length);
        }
        line = buf;
    }

    ok = words_parse_partial(words, line, line + parse_length, &error_message);
    assert_int_equal(ok, test->expect_ok);

    if (test->expect_ok) {
        size_t n_words = 0;
        for (size_t i = 0; i < MAX_WORDS && test->words[i] != NULL; i++) {
            n_words++;
        }
        assert_int_equal(words->n_words, n_words);
        for (size_t i = 0; i < n_words; i++) {
            assert_string_equal(words->words[i], test->words[i]);
        }
    }
    else {
        assert_string_equal(error_message_get(&error_message), test->error);
    }

    free(buf);
    error_message_fini(&error_message);
    words_free(words);
}

int main(void) {
    return run_test_table("shell_words", run_test, test_name, (void *)tests, sizeof(tests[0]), sizeof(tests) / sizeof(tests[0]));
}
