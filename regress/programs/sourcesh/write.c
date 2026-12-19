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
#include "zipconf.h"

#include <stdlib.h>
#include <string.h>

/* clang-format off */
#define ARGUMENT_DATA 1

argument_definition_t write_arguments[] = {
    SOURCE_ARGUMENTS,
    {"data", "data to write in hex format", argument_type_string, ARGUMENT_REQUIRED, {.string = NULL }}
};

/* clang-format on */

bool write_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;
    const char *hex_data = invocation->arguments[ARGUMENT_DATA].string;
    zip_uint8_t *data = decode_hex(hex_data, error_message);
    zip_int64_t written;

    if (data == NULL) {
        return false;
    }

    written = zip_source_write(source, data, strlen(hex_data) / 2);
    free(data);
    if (written < 0) {
        error_message_set_format(error_message, "can't write to source: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }
    else if (written != (zip_int64_t)(strlen(hex_data) / 2)) {
        error_message_set_format(error_message, "can't write all data to source: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(write, "Begin writing to a source");
