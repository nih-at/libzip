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

#include "zipsh.h"

#include <stdlib.h>
#include <string.h>

#include "compat/src_compat.h"
#include "escape.h"

#define ARGUMENT_PATTERN 0

/* clang-format off */
argument_definition_t list_arguments[] = {
    { "pattern", "pattern of files to list", argument_type_string, ARGUMENT_OPTIONAL, {.string = NULL}}
};

option_definition_t list_options[] = {
    CHANGED_FLAGS_OPTIONS
};

bool list_implementation(invocation_t *invocation, error_message_t *error_message) {
    zip_int64_t num_entries = zip_get_num_entries(archive, 0);
    const char *pattern = invocation->arguments[ARGUMENT_PATTERN].string;

    for (zip_int64_t i = 0; i < num_entries; i++) {
        const char *name = zip_get_name(archive, i, 0);
        if (name == NULL) {
            continue;
        }
        if (pattern == NULL || fnmatch(pattern, name, 0) == 0) {
            char *escaped_name = escape_control_characters(name, strlen(name), NULL);
            if (escaped_name == NULL) {
                error_message_set(error_message, "out of memory");
                return false;
            }
            printf("%s\n", escaped_name);
            free(escaped_name);
        }
    }
    return true;
}

COMMAND_NO_OPTIONS(list, "list the contents of the archive");
