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
#include "zipint.h"

#include <stdio.h>

/* clang-format off */
argument_definition_t supports_arguments[] = {
    SOURCE_ARGUMENTS
};

static argument_type_enum_entry_t source_commands[] = {
    {"accept_empty", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_ACCEPT_EMPTY)}},
    {"at_eof", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_AT_EOF)}},
    {"begin_write_cloning", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_BEGIN_WRITE_CLONING)}},
    {"begin_write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_BEGIN_WRITE)}},
    {"close", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_CLOSE)}},
    {"commit_write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_COMMIT_WRITE)}},
    {"error", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_ERROR)}},
    {"free", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_FREE)}},
    {"get_dos_time", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_GET_DOS_TIME)}},
    {"get_file_attributes", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_GET_FILE_ATTRIBUTES)}},
    {"open", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_OPEN)}},
    {"reached_eof", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_REACHED_EOF)}},
    {"read", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_READ)}},
    {"remove", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_REMOVE)}},
    {"rollback_write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_ROLLBACK_WRITE)}},
    {"seek_write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_SEEK_WRITE)}},
    {"seek", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_SEEK)}},
    {"stat", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_STAT)}},
    {"supports_reopen", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_SUPPORTS_REOPEN)}},
    {"supports", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_SUPPORTS)}},
    {"tell_write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_TELL_WRITE)}},
    {"tell", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_TELL)}},
    {"write", {.i64 = ZIP_SOURCE_MAKE_COMMAND_BITMASK(ZIP_SOURCE_WRITE)}},
    {NULL, {0}}
};

const argument_type_t argument_type_source_command_instance = ARGUMENT_TYPE_ENUM("source_command", source_commands);
/* clang-format on */

bool supports_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;
    bool first = true;

    zip_int64_t ret = zip_source_supports(source);
    if (ret < 0) {
        error_message_set_format(error_message, "can't tell position: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    for (size_t i = 0; source_commands[i].string != NULL; i++) {
        if ((ret & source_commands[i].value.i64) != 0) {
            if (!first) {
                printf(", ");
            }
            printf("%s", source_commands[i].string);
            first = false;
        }
    }

    if (!first) {
        printf("\n");
    }

    return true;
}

COMMAND_NO_OPTIONS(supports, "Check what operations are supported by a source");
