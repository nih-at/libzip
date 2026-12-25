#include "sourcesh.h"

/* clang-format off */
#define ARGUMENT_OFFSET 1

const argument_definition_t begin_write_cloning_arguments[] = {
    SOURCE_ARGUMENTS,
    {"offset", "number of bytes to clone", argument_type_uint64, ARGUMENT_REQUIRED, {.u64 = 0}}
};
/* clang-format on */

bool begin_write_cloning_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;
    zip_uint64_t offset = invocation->arguments[ARGUMENT_OFFSET].u64;

    if (zip_source_begin_write_cloning(source, offset) < 0) {
        error_message_set_format(error_message, "can't begin writing cloning to source: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(begin_write_cloning, "Begin writing to a source while cloning initial data");
