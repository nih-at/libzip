#include "sourcesh.h"
#include "zipint.h"

#include <stdlib.h>

/* clang-format off */

#define ARGUMENT_DESTINATION 1
#define ARGUMENT_CHUNK_SIZE 2

const argument_definition_t copy_arguments[] = {
    SOURCE_ARGUMENTS,
    { "destination", "destination source to write to", argument_type_source, ARGUMENT_REQUIRED, {.pointer = NULL} },
    { "chunk_size", "chunk size for reads", argument_type_uint64, ARGUMENT_OPTIONAL, {.u64 = BUFSIZE} }
};
/* clang-format on */

bool copy_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;
    zip_source_t *destination = invocation->arguments[ARGUMENT_DESTINATION].pointer;
    zip_uint64_t chunk_size = invocation->arguments[ARGUMENT_CHUNK_SIZE].u64;
    zip_uint8_t *buffer;
    zip_int64_t n;
    zip_int64_t written;

    if (chunk_size == 0 || chunk_size > ZIP_INT64_MAX) {
        error_message_set(error_message, "invalid chunk size");
        return false;
    }
#if SIZE_MAX < ZIP_INT64_MAX
    if (chunk_size > SIZE_MAX) {
        error_message_set(error_message, "invalid chunk size");
        return false;
    }
#endif

    buffer = (zip_uint8_t *)malloc((size_t)chunk_size);
    if (buffer == NULL) {
        error_message_set(error_message, "out of memory");
        return false;
    }

    for (;;) {
        n = zip_source_read(source, buffer, chunk_size);
        if (n < 0) {
            error_message_set_format(error_message, "can't read from source: %s", zip_error_strerror(zip_source_error(source)));
            free(buffer);
            return false;
        }
        if (n == 0) {
            break;
        }

        written = zip_source_write(destination, buffer, (zip_uint64_t)n);
        if (written < 0) {
            error_message_set_format(error_message, "can't write to source: %s", zip_error_strerror(zip_source_error(destination)));
            free(buffer);
            return false;
        }
        if (written != n) {
            error_message_set(error_message, "short write to destination source");
            free(buffer);
            return false;
        }
    }

    free(buffer);
    return true;
}

COMMAND_NO_OPTIONS(copy, "Copy data from one source to another");
