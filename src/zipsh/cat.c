/*
  Copyright (C) 2026 Dieter Baron and Thomas Klausner

  This file is part of libzip, a library to manipulate ZIP archives.
  The authors can be contacted at <info@libzip.org>

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:
  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.
  3. The names of the authors may not be used to endorse or promote
     products derived from this software without specific prior
     written permission.

  THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS
  OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
  GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
  IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
  OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include <errno.h>
#include <string.h>

#include "shell.h"
#include "zipsh.h"

#define ARGUMENT_START 1
#define ARGUMENT_LENGTH 2

/* clang-format off */
argument_definition_t cat_arguments[] = {
    FILE_REFERENCE_ARGUMENTS,
    {"start", "starting offset in the file", argument_type_uint64, ARGUMENT_OPTIONAL, {.u64 = 0}},
    {"length", "number of bytes to read from the file", argument_type_int64, ARGUMENT_OPTIONAL, {.i64 = -1}},
};

option_definition_t cat_options[] = {
    FILE_REFERENCE_OPTIONS,
    {'c', "compressed", NULL, "read raw compressed data", NULL},
    {'e', "encrypted", NULL, "read raw encrypted data", NULL},
    {'h', "hex", NULL, "output data in hexadecimal format", NULL}
};

struct cat_context {
    zip_uint64_t start;
    zip_int64_t length;
    zip_flags_t flags;
    bool hex;
};

typedef struct cat_context cat_context_t;
/* clang-format on */

bool cat_setup(invocation_t *invocation, void *context, file_matches_t *matches, error_message_t *error_message) {
    cat_context_t *cat_context = (cat_context_t *)context;
    cat_context->start = invocation->arguments[ARGUMENT_START].u64;
    cat_context->length = invocation->arguments[ARGUMENT_LENGTH].i64;
    cat_context->flags = 0;
    if (invocation_get_option(invocation, 'c') != NULL) {
        cat_context->flags |= ZIP_FL_COMPRESSED;
    }
    if (invocation_get_option(invocation, 'e') != NULL) {
        cat_context->flags |= ZIP_FL_ENCRYPTED;
    }
    cat_context->hex = invocation_get_option(invocation, 'h') != NULL;

    return true;
}

bool cat_execute(invocation_t *invocation, void *context_v, file_matches_t *matches, file_reference_t *file_ref, error_message_t *error_message) {
    cat_context_t *context = (cat_context_t *)context_v;
    zip_error_t error;
    zip_source_t *src;
    zip_int64_t n;
    char buf[8192];

    zip_error_init(&error);

    if ((src = zip_source_zip_file_create(archive, file_ref->index, matches->flags | context->flags, context->start, context->length, NULL, &error)) == NULL) {
        error_message_set_format(error_message, "can't open file %s: %s", file_ref->error_info, zip_error_strerror(&error));
        zip_error_fini(&error);
        return false;
    }
    zip_error_fini(&error);

    if (zip_source_open(src) < 0) {
        error_message_set_format(error_message, "can't open file %s: %s", file_ref->error_info, zip_error_strerror(zip_source_error(src)));
        zip_source_free(src);
        return false;
    }
    while ((n = zip_source_read(src, buf, sizeof(buf))) > 0) {
        if (context->hex) {
            zip_int64_t i;
            for (i = 0; i < n; i++) {
                printf("%02x", (unsigned char)buf[i]);
            }
        }
        else if (fwrite(buf, (size_t)n, 1, stdout) != 1) {
            if (error_message) {
                error_message_set_format(error_message, "can't write file contents: %s", strerror(errno));
            }
            zip_source_free(src);
            return false;
        }
    }
    if (n == -1) {
        error_message_set_format(error_message, "can't read file %s: %s", file_ref->error_info, zip_error_strerror(zip_source_error(src)));
        zip_source_free(src);
        return false;
    }
    if (zip_source_close(src) < 0) {
        error_message_set_format(error_message, "can't close file %s: %s", file_ref->error_info, zip_error_strerror(zip_source_error(src)));
        zip_source_free(src);
        return false;
    }
    if (context->hex) {
        printf("\n");
    }
    zip_source_free(src);
    return true;
}

bool cat_implementation(invocation_t *invocation, error_message_t *error_message) {
    cat_context_t context;
    file_reference_command_t command = {cat_setup, cat_execute, NULL, &context};
    return file_reference_command_execute(&command, invocation, error_message);
}

COMMAND(cat, "show contents of file in archive");
