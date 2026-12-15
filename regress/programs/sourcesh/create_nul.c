#include "regress_sources.h"
#include "sourcesh.h"

#include <stdlib.h>
#include <string.h>

/* clang-format off */

#define ARGUMENT_LENGTH 1

const argument_definition_t create_nul_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    { "length", "length of the NUL source", argument_type_uint64,ARGUMENT_REQUIRED, {.u64= 0} }
};
/* clang-format on */

bool create_nul_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    zip_uint64_t length = invocation->arguments[ARGUMENT_LENGTH].u64;
    zip_error_t zip_error;
    zip_source_t *source;

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    zip_error_init(&zip_error);
    source = source_nul_create(length, &zip_error);
    if (!source) {
        error_message_set_format(error_message, "can't create NUL source: %s", zip_error_strerror(&zip_error));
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

COMMAND_NO_OPTIONS(create_nul, "Create a NUL source");
