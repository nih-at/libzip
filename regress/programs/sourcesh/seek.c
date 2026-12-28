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

/* clang-format off */
static argument_type_enum_entry_t seek_whence[] = {
    {"set", {.i16 = SEEK_SET } },
    {"current", {.i16 = SEEK_CUR } },
    {"end", {.i16 = SEEK_END } },
    {NULL, {0}}
};

const argument_type_t argument_type_seek_whence_instance = ARGUMENT_TYPE_ENUM("seek_whence", seek_whence);

#define ARGUMENT_OFFSET 1
#define ARGUMENT_WHENCE 2

argument_definition_t seek_arguments[] = {
    SOURCE_ARGUMENTS,
    {"offset", "offset to seek to", argument_type_int64,ARGUMENT_REQUIRED, {.u64 = 0} },
    {"whence", "seek whence", argument_type_seek_whence, ARGUMENT_OPTIONAL, { .i16 = SEEK_SET } }
};
/* clang-format on */

bool seek_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_source_t *source = invocation->arguments[ARGUMENT_SOURCE].pointer;

    if (zip_source_seek(source, invocation->arguments[ARGUMENT_OFFSET].i64, invocation->arguments[ARGUMENT_WHENCE].i16) < 0) {
        error_message_set_format(error_message, "can't seek: %s", zip_error_strerror(zip_source_error(source)));
        return false;
    }

    return true;
}

COMMAND_NO_OPTIONS(seek, "Seek within a source");
