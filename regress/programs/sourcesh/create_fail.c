#include "regress_sources.h"
#include "sourcesh.h"

/* clang-format off */

#define ARGUMENT_LOWER_SOURCE 1
#define ARGUMENT_FAIL_COMMANDS 2

const argument_definition_t create_fail_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    {"lower", "lower source to wrap", argument_type_source, ARGUMENT_REQUIRED, {.pointer = NULL}},
    {"command", "commands that should fail", argument_type_source_command, ARGUMENT_COLLECT, {.i64 = 0}}
};
/* clang-format on */

bool create_fail_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    zip_source_t *lower_source = invocation->arguments[ARGUMENT_LOWER_SOURCE].pointer;
    zip_int64_t fail_commands = 0;
    zip_error_t zip_error;
    zip_source_t *source;

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    for (size_t i = ARGUMENT_FAIL_COMMANDS; i < invocation->n_arguments; i++) {
        fail_commands |= invocation->arguments[i].i64;
    }

    zip_error_init(&zip_error);
    source = source_fail_create(lower_source, fail_commands, &zip_error);
    if (!source) {
        error_message_set_format(error_message, "can't create fail source: %s", zip_error_strerror(&zip_error));
        zip_error_fini(&zip_error);
        return false;
    }
    zip_error_fini(&zip_error);

    if (!add_opened_source(source_name, source, error_message)) {
        zip_source_free(source);
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(create_fail, "Create a source that fails specified commands");
