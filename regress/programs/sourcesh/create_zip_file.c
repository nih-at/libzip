#include "sourcesh.h"

/* clang-format off */

#define ARGUMENT_ARCHIVE 1
#define ARGUMENT_FILENAME 2
#define ARGUMENT_START 3
#define ARGUMENT_LENGTH 4

const argument_definition_t create_zip_file_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    { "archive", "archive file to open", argument_type_filename, ARGUMENT_REQUIRED, {.string = NULL} },
    { "file", "file name in archive", argument_type_string, ARGUMENT_REQUIRED, {.string = NULL} },
    { "start", "start offset", argument_type_uint64, ARGUMENT_OPTIONAL, {.u64 = 0} },
    { "length", "length to read", argument_type_int64, ARGUMENT_OPTIONAL, {.i64 = -1} }
};

const option_definition_t create_zip_file_options[] = {
    { 'p', "password", "password", "password for decrypting the file", argument_type_string },
    { 's', "source", NULL, "treat archive argument as an existing source name", NULL }
};
/* clang-format on */

bool create_zip_file_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    const char *archive_name = invocation->arguments[ARGUMENT_ARCHIVE].string;
    const char *filename = invocation->arguments[ARGUMENT_FILENAME].string;
    zip_uint64_t start = invocation->arguments[ARGUMENT_START].u64;
    zip_int64_t length = invocation->arguments[ARGUMENT_LENGTH].i64;
    argument_t *password_option = invocation_get_option(invocation, 'p');
    const char *password = password_option != NULL ? password_option->string : NULL;
    bool from_source = invocation_get_option(invocation, 's') != NULL;
    zip_error_t zip_error;
    zip_t *za;
    zip_int64_t index;
    zip_source_t *source;
    int err;

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    if (from_source) {
        zip_source_t *archive_source = find_opened_source(archive_name, error_message);
        if (archive_source == NULL) {
            return false;
        }
        zip_source_keep(archive_source);
        zip_error_init(&zip_error);
        za = zip_open_from_source(archive_source, ZIP_RDONLY, &zip_error);
        if (za == NULL) {
            error_message_set_format(error_message, "can't open archive from source '%s': %s", archive_name, zip_error_strerror(&zip_error));
            zip_error_fini(&zip_error);
            zip_source_free(archive_source);
            return false;
        }
        zip_error_fini(&zip_error);
    }
    else {
        za = zip_open(archive_name, ZIP_RDONLY, &err);
        if (za == NULL) {
            zip_error_init_with_code(&zip_error, err);
            error_message_set_format(error_message, "can't open archive '%s': %s", archive_name, zip_error_strerror(&zip_error));
            zip_error_fini(&zip_error);
            return false;
        }
    }

    index = zip_name_locate(za, filename, 0);
    if (index < 0) {
        error_message_set_format(error_message, "can't find file '%s' in archive '%s': %s", filename, archive_name, zip_strerror(za));
        zip_discard(za);
        return false;
    }

    zip_error_init(&zip_error);
    source = zip_source_zip_file_create(za, (zip_uint64_t)index, 0, start, length, password, &zip_error);
    if (source == NULL) {
        error_message_set_format(error_message, "can't create zip file source from '%s': %s", archive_name, zip_error_strerror(&zip_error));
        zip_error_fini(&zip_error);
        zip_discard(za);
        return false;
    }
    zip_error_fini(&zip_error);

    if (!add_opened_source_with_archive(source_name, source, za, error_message)) {
        zip_source_free(source);
        zip_discard(za);
        return false;
    }

    return true;
}

COMMAND(create_zip_file, "Create a source from an entry in a zip archive");
