#include "regress_sources.h"
#include "sourcesh.h"

#include <stdlib.h>
#include <string.h>

/* clang-format off */

#define ARGUMENT_FNAME 1

const argument_definition_t create_hole_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    { "fname", "name of the hole source", argument_type_string, ARGUMENT_REQUIRED, {.string= NULL} },
};

const option_definition_t create_hole_options[] = {
    {'c', "create", NULL,  "create file if it doesn't exist", NULL }, 
    {'t', "truncate", NULL, "truncate file", NULL },
};
/* clang-format on */

bool create_hole_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    const char *fname = invocation->arguments[ARGUMENT_FNAME].string;
    zip_error_t zip_error;
    zip_source_t *source;
    int flags = 0;

    if (invocation_get_option(invocation, 'c')) {
        flags |= ZIP_CREATE;
    }
    if (invocation_get_option(invocation, 't')) {
        flags |= ZIP_TRUNCATE;
    }

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    zip_error_init(&zip_error);
    source = source_hole_create(fname, flags, &zip_error);
    if (!source) {
        error_message_set_format(error_message, "can't create hole source: %s", zip_error_strerror(&zip_error));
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

COMMAND(create_hole, "Create a hole source");
