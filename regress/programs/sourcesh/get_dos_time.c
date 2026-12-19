#include "sourcesh.h"
#include "zipint.h"

#include <stdio.h>

/* clang-format off */
const argument_definition_t get_dos_time_arguments[] = {
    SOURCE_ARGUMENTS
};
/* clang-format on */

bool get_dos_time_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;
    zip_dostime_t dostime;
    int ret;

    dostime.time = 0;
    dostime.date = 0;

    if ((ret = zip_source_get_dos_time(source, &dostime)) < 0) {
        error_message_set_format(error_message, "can't get DOS time from source: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    if (ret == 0) {
        printf("none\n");
    }
    else {
        printf("%04x %04x\n", (unsigned int)dostime.date, (unsigned int)dostime.time);
    }

    return true;
}

COMMAND_NO_OPTIONS(get_dos_time, "Get DOS modification time of a source");
