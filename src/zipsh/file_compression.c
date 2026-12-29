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

#define ARGUMENT_METHOD 1
#define ARGUMENT_COMPRESSION_FLAGS 2

/* clang-format off */
argument_definition_t file_compression_arguments[] = {
    FILE_REFERENCE_ARGUMENTS,
    {"method", "compression method for the file in the archive", argument_type_compression_method, ARGUMENT_OPTIONAL, {.u64 = ZIP_UINT64_MAX}},
    {"compression_flags", "compression flags for the file in the archive", argument_type_uint32, ARGUMENT_OPTIONAL, {.u32 = 0}}
};

option_definition_t file_compression_options[] = {
    FILE_REFERENCE_OPTIONS,
};
/* clang-format on */

bool file_compression_execute(invocation_t *invocation, void *context, file_matches_t *matches, file_reference_t *file_ref, error_message_t *error_message) {
    bool result = true;
    if (invocation->arguments[ARGUMENT_METHOD].u64 == ZIP_UINT64_MAX) {
        zip_stat_t stat;
        if (zip_stat_index(archive, file_ref->index, matches->flags, &stat) < 0) {
            error_message_set_format(error_message, "can't get file info for %s: %s", file_ref->error_info, zip_strerror(archive));
            return false;
        }

        argument_t compression_method;
        compression_method.u16 = stat.comp_method;
        printf("%s\n", enum_argument_to_string(argument_type_compression_method, compression_method, true));
        return true;
    }
    else {
        zip_int32_t method = invocation->arguments[ARGUMENT_METHOD].u16;

        /* ZIP_CM_DEFAULT is negative, but the argument is unsigned. */
        if (method == (zip_uint16_t)ZIP_CM_DEFAULT) {
            method = ZIP_CM_DEFAULT;
        }
        if (zip_set_file_compression(archive, file_ref->index, method, invocation->arguments[ARGUMENT_COMPRESSION_FLAGS].u32) < 0) {
            error_message_set_format(error_message, "can't set compression method for %s: %s", file_ref->error_info, zip_strerror(archive));
            result = false;
        }
    }

    return result;
}

bool file_compression_implementation(invocation_t *invocation, error_message_t *error_message) {
    file_reference_command_t command = {NULL, file_compression_execute, NULL, NULL};
    return file_reference_command_execute(&command, invocation, error_message);
}

COMMAND(file_compression, "get or set compression method for file in archive");
