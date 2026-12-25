#include "sourcesh.h"

#include <stdio.h>

/* clang-format off */
const argument_definition_t is_deleted_arguments[] = {
    SOURCE_ARGUMENTS
};
/* clang-format on */

bool is_deleted_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;

    printf("%s\n", zip_source_is_deleted(source) ? "true" : "false");

    return true;
}

COMMAND_NO_OPTIONS(is_deleted, "Check if source is deleted");
