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
#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "zip.h"
#include "zipsh.h"

#define ARGUMENT_ID 1
#define ARGUMENT_INDEX 2
#define ARGUMENT_DATA 3

/* clang-format off */
argument_definition_t extra_field_replace_arguments[] = {
    FILE_REFERENCE_ARGUMENTS,
    {"id", "ID of the extra field", argument_type_uint16, ARGUMENT_REQUIRED, {.u16 = 0}},
    {"index", "index of the extra field to replace (default: create new extra field)", argument_type_uint16, ARGUMENT_REQUIRED, {.u16 = ZIP_EXTRA_FIELD_NEW}},
    {"data", "data for the extra field (in hex format)", argument_type_string, ARGUMENT_REQUIRED, {.string = NULL}},
};

option_definition_t extra_field_replace_options[] = {
    FILE_REFERENCE_OPTIONS,
    EXTRA_FIELD_OPTIONS,
};

struct context {
    extra_field_options_t *options;
    zip_uint16_t length;
    const zip_uint8_t *data;
};

typedef struct context context_t;
/* clang-format on */


bool extra_field_replace_setup(invocation_t *invocation, void *context_v, file_matches_t *matches, error_message_t *error_message) {
    context_t *context = (context_t *)context_v;

    if ((context->options = extra_field_options_create(invocation, error_message)) == NULL) {
        return false;
    }

    if ((context->data = decode_hex(invocation->arguments[ARGUMENT_DATA].string, error_message)) == NULL) {
        return false;
    }
    else {
        size_t data_length = strlen(invocation->arguments[ARGUMENT_DATA].string) / 2;
        if (data_length > ZIP_UINT16_MAX) {
            error_message_set(error_message, "data too long");
            return false;
        }
        context->length = (zip_uint16_t)data_length;
    }

    return true;
}

bool extra_field_replace_cleanup(invocation_t *invocation, void *context_v, file_matches_t *matches, error_message_t *error_message) {
    context_t *context = (context_t *)context_v;

    extra_field_options_free(context->options);
    if (context->data != NULL) {
        free((void *)context->data);
    }

    return true;
}

bool extra_field_replace_execute(invocation_t *invocation, void *context_v, file_matches_t *matches, file_reference_t *file_ref, error_message_t *error_message) {
    context_t *context = (context_t *)context_v;

    if (zip_file_extra_field_set(archive, file_ref->index, invocation->arguments[ARGUMENT_ID].u16, invocation->arguments[ARGUMENT_INDEX].u16, context->data, context->length, context->options->flags) < 0) {
        error_message_set_format(error_message, "can't set extra field for %s: %s", file_ref->error_info, zip_strerror(archive));
        return false;
    }

    return true;
}

bool extra_field_replace_implementation(invocation_t *invocation, error_message_t *error_message) {
    context_t context = {NULL, 0, NULL};
    file_reference_command_t command = {extra_field_replace_setup, extra_field_replace_execute, extra_field_replace_cleanup, &context};
    return file_reference_command_execute(&command, invocation, error_message);
}

COMMAND(extra_field_replace, "replace extra field for file in archive");
