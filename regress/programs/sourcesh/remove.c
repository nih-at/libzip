#include "sourcesh.h"
#include "zipint.h"

/* clang-format off */
const argument_definition_t remove_arguments[] = {
    SOURCE_ARGUMENTS
};
/* clang-format on */

bool remove_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;

    if (zip_source_remove(source) < 0) {
        error_message_set_format(error_message, "can't remove source: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(remove, "Remove a source");
