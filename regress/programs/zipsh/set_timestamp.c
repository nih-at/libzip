/* Regression-only command: fix the timestamp of a generated fixture. */
#include "zip.h"
#include "zipsh.h"

argument_definition_t set_timestamp_arguments[] = {
    {"index", "file index", argument_type_uint64, ARGUMENT_REQUIRED, {.u64 = 0}},
    {"mtime", "seconds since Unix epoch", argument_type_int64, ARGUMENT_REQUIRED, {.i64 = 0}},
};

option_definition_t set_timestamp_options[] = {FLAGS_OPTIONS};

bool set_timestamp_implementation(invocation_t *invocation, error_message_t *error_message) {
    if (zip_file_set_mtime(archive, invocation->arguments[0].u64, (time_t)invocation->arguments[1].i64, 0) < 0) {
        error_message_set_format(error_message, "can't set modification time: %s", zip_strerror(archive));
        return false;
    }
    return true;
}

COMMAND(set_timestamp, "set deterministic modification time");
