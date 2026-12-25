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

#include "sourcesh.h"

#include <stdio.h>

/* clang-format off */

#define ARGUMENT_FILENAME 1
#define ARGUMENT_START 2
#define ARGUMENT_LENGTH 3

const argument_definition_t create_filep_arguments[] = {
    CREATE_SOURCE_ARGUMENTS,
    { "filename", "file to use", argument_type_filename },
    { "start", "start offset", argument_type_uint64, ARGUMENT_OPTIONAL, {.u64 = 0} },
    { "length", "length to read, 0 for to end of file, -2 for unchecked", argument_type_int64, ARGUMENT_OPTIONAL, {.i64 = 0} }
};
/* clang-format on */

bool create_filep_implementation(invocation_t *invocation, error_message_t *error_message) {
    const char *source_name = invocation->arguments[ARGUMENT_SOURCE].string;
    const char *filename = invocation->arguments[ARGUMENT_FILENAME].string;
    zip_error_t zip_error;
    zip_source_t *source;

    if (is_source_opened(source_name)) {
        error_message_set_format(error_message, "source '%s' already created", source_name);
        return false;
    }

    FILE *file = fopen(filename, "rb");
    if (file == NULL) {
        error_message_set_format(error_message, "can't open file '%s'", filename);
        return false;
    }

    zip_error_init(&zip_error);
    source = zip_source_filep_create(file, invocation->arguments[ARGUMENT_START].u64, invocation->arguments[ARGUMENT_LENGTH].i64, &zip_error);
    if (!source) {
        fclose(file);
        error_message_set_format(error_message, "can't create file source from '%s': %s", filename, zip_error_strerror(&zip_error));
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

COMMAND_NO_OPTIONS(create_filep, "Create a file source from an open FILE *");
