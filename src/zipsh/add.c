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

#include "zip.h"
#include "zipsh.h"

#define ARGUMENT_NAME 0
#define ARGUMENT_FILE 1
#define ARGUMENT_START 2
#define ARGUMENT_LENGTH 3

/* clang-format off */
argument_definition_t add_arguments[] = {
    {"name", "name of new file in archive", argument_type_string, ARGUMENT_REQUIRED, {.string = NULL}},
    {"file", "file or data to add", argument_type_filename, ARGUMENT_REQUIRED, {.string = NULL}},
    {"start", "starting offset in the file", argument_type_uint64, ARGUMENT_OPTIONAL, {.u64 = 0}},
    {"length", "number of bytes to read from the file", argument_type_int64, ARGUMENT_OPTIONAL, {.i64 = -1}},
};

option_definition_t add_options[] = {
    ENCODING_FLAGS_OPTIONS,
    {'d', "data", NULL, ""}
};
/* clang-format on */

bool add_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source;
    bool is_data = invocation_get_option(invocation, 'd');
    zip_uint64_t start = invocation->arguments[ARGUMENT_START].u64;
    zip_int64_t len = invocation->arguments[ARGUMENT_LENGTH].i64;


    if (is_data) {
        const char *data = invocation->arguments[ARGUMENT_FILE].string;
        size_t data_length = strlen(data);
        char *copy = NULL;

        if (start > data_length) {
            if (error_message) {
                error_message_set_format(error_message, "start offset out of range: '%" PRIu64 "'", start);
            }
            return false;
        }
        if (len < 0) {
            len = data_length - start;
        }
        else if (start + len > data_length) {
            if (error_message) {
                error_message_set_format(error_message, "length out of range: '%" PRId64 "'", len);
            }
            return false;
        }
        if (len > 0) {
            if ((copy = (char *)malloc((size_t)len)) == NULL) {
                if (error_message) {
                    error_message_set(error_message, "can't allocate memory");
                }
                return false;
            }
            (void)memcpy(copy, data + start, (size_t)len);
        }
        source = zip_source_buffer(archive, copy, (zip_uint64_t)len, copy != NULL);
        if (source == NULL) {
            free(copy);
        }
    }
    else {
        source = zip_source_file(archive, invocation->arguments[ARGUMENT_FILE].string, start, len);
    }
    if (source == NULL) {
        if (error_message) {
            error_message_set_format(error_message, "can't create zip source: '%s'", zip_strerror(archive));
        }
        return false;
    }
    if (zip_file_add(archive, invocation->arguments[ARGUMENT_NAME].string, source, get_flags(invocation)) < 0) {
        if (error_message) {
            error_message_set_format(error_message, "can't add file to archive: '%s'", zip_strerror(archive));
        }
        zip_source_free(source);
        return false;
    }

    return true;
}

COMMAND(add, "add file to archive");
