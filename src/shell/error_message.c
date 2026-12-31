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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "escape.h"
#include "shell.h"

#include "compat/src_compat.h"

void error_message_init(error_message_t *error) {
    if (error == NULL) {
        return;
    }
    error->message = NULL;
    error->free_message = false;
}

void error_message_set(error_message_t *error, const char *message) {
    if (error == NULL) {
        return;
    }

    error_message_fini(error);
    error->message = (char *)message;
    error->free_message = false;
}

void error_message_set_format(error_message_t *error, const char *format, ...) {
    char *message, *escaped_message;
    va_list args;

    if (error == NULL) {
        return;
    }

    error_message_fini(error);

    va_start(args, format);
    if (vasprintf(&message, format, args) == -1) {
        error->message = "out of memory";
        error->free_message = false;
    }
    else {
        /* Arguments can be names from an archive. */
        escaped_message = escape_control_characters(message, strlen(message), NULL);
        free(message);
        error->message = escaped_message != NULL ? escaped_message : "out of memory";
        error->free_message = escaped_message != NULL;
    }
    va_end(args);
}

void error_message_fini(error_message_t *error) {
    if (error == NULL) {
        return;
    }
    if (error->free_message) {
        free(error->message);
    }
    error->message = NULL;
    error->free_message = false;
}

const char *error_message_get(const error_message_t *error) {
    if (error == NULL || error->message == NULL) {
        return "no error";
    }
    return error->message;
}
