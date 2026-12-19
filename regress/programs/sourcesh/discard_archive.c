#include "sourcesh.h"

/* clang-format off */
const argument_definition_t discard_archive_arguments[] = {
    SOURCE_ARGUMENTS
};
/* clang-format on */

bool discard_archive_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;

    return discard_opened_source_archive(source, error_message);
}

COMMAND_NO_OPTIONS(discard_archive, "Discard the archive associated with a source");
