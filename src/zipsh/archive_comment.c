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

#include "escape.h"
#include "zip.h"
#include "zipsh.h"

#define ARGUMENT_COMMENT 0

/* clang-format off */
argument_definition_t archive_comment_arguments[] = {
    {"comment", "comment for the file in the archive", argument_type_string, ARGUMENT_OPTIONAL, {.string = NULL}},
};

option_definition_t archive_comment_options[] = {
    CHANGED_FLAGS_OPTIONS, \
    {'h', "hex", NULL, "use hexadecimal format for comment", NULL}
};
/* clang-format on */

void print_comment(const char *comment, size_t comment_len, bool hex) {
    if (comment_len == 0) {
        return;
    }

    if (hex) {
        print_hex((const zip_uint8_t *)comment, comment_len);
    }
    else {
        char *escaped_comment = escape_control_characters(comment, comment_len, "\t\n\r");
        if (escaped_comment == NULL) {
            fprintf(stderr, "out of memory\n");
            return;
        }
        for (const char *p = escaped_comment; *p != '\0'; p++) {
            /* Normalize line endings. Otherwise, Windows will produce extra blank lines for DOS style line endings. */
            if (*p == '\r') {
                if (p[1] != '\n') {
                    fputc('\n', stdout);
                }
                continue;
            }
            fputc(*p, stdout);
        }
        fputc('\n', stdout);
        free(escaped_comment);
    }
}

bool archive_comment_implementation(invocation_t *invocation, error_message_t *error_message) {
    bool result = true;
    bool hex = invocation_get_option(invocation, 'h');
    const char *comment = invocation->arguments[ARGUMENT_COMMENT].string;

    if (comment == NULL) {
        int comment_len;
        const char *existing_comment = zip_get_archive_comment(archive, &comment_len, get_flags(invocation));
        if (existing_comment == NULL) {
            error_message_set_format(error_message, "can't get archive comment: %s", zip_strerror(archive));
            return false;
        }

        print_comment(existing_comment, comment_len, hex);
        return true;
    }
    else {
        char *decoded_comment = NULL;
        size_t comment_length = strlen(comment);
        if (hex) {
            decoded_comment = (char *)decode_hex(comment, error_message);
            if (!decoded_comment) {
                error_message_set(error_message, "invalid hex comment");
                return false;
            }
            comment = decoded_comment;
            comment_length /= 2;
        }
        if (comment_length > ZIP_UINT16_MAX) {
            error_message_set(error_message, "comment too long");
            free(decoded_comment);
            return false;
        }
        if (zip_set_archive_comment(archive, comment, (zip_uint16_t)comment_length) < 0) {
            error_message_set_format(error_message, "can't set archive comment: %s", zip_strerror(archive));
            result = false;
        }
        if (decoded_comment) {
            free(decoded_comment);
        }
    }

    return result;
}

COMMAND(archive_comment, "get or set comment for file in archive");
