#include "sourcesh.h"
#include "zipint.h"

/* clang-format off */

#define ARGUMENT_LOWER_SOURCE 1
#define ARGUMENT_METHOD 2
#define ARGUMENT_COMPRESSION_FLAGS 3

const argument_definition_t create_compress_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    { "lower_source", "name of lower source", argument_type_source, ARGUMENT_REQUIRED, {.pointer = NULL} },
    { "method", "compression method", argument_type_compression_method, ARGUMENT_REQUIRED, {.u16 = 0} },
    { "compression_flags", "compression flags", argument_type_uint32, ARGUMENT_OPTIONAL, {.u32 = 0} }
};
/* clang-format on */

bool create_compress_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    zip_source_t *lower_source = invocation->arguments[ARGUMENT_LOWER_SOURCE].pointer;
    zip_int32_t method = (zip_int16_t)invocation->arguments[ARGUMENT_METHOD].u16;
    zip_uint32_t compression_flags = invocation->arguments[ARGUMENT_COMPRESSION_FLAGS].u32;
    zip_error_t zip_error;
    zip_source_t *source;

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    zip_error_init(&zip_error);
    source = zip_source_compress_create(lower_source, method, compression_flags, &zip_error);
    if (!source) {
        error_message_set_format(error_message, "can't create compress source: %s", zip_error_strerror(&zip_error));
        zip_error_fini(&zip_error);
        return false;
    }
    zip_error_fini(&zip_error);
    zip_source_keep(lower_source);

    if (!add_opened_source(source_name, source, error_message)) {
        zip_source_free(source);
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(create_compress, "Create a compression source");
