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

extra_field_options_t *extra_field_options_create(invocation_t *invocation, error_message_t *error_message) {
    extra_field_options_t *options;
    argument_t *arg;

    options = malloc(sizeof(extra_field_options_t));
    if (!options) {
        error_message_set(error_message, "Memory allocation failed");
        return NULL;
    }

    if ((arg = invocation_get_option(invocation, 'I'))) {
        options->id = arg->u16;
        options->id_specified = true;
    }
    else {
        options->id = 0;
        options->id_specified = false;
    }

    options->flags = 0;
    if ((arg = invocation_get_option(invocation, 'c'))) {
        options->flags |= ZIP_FL_CENTRAL;
    }
    if ((arg = invocation_get_option(invocation, 'l'))) {
        options->flags |= ZIP_FL_LOCAL;
    }
    if (options->flags == 0) {
        options->flags = ZIP_FL_CENTRAL | ZIP_FL_LOCAL;
    }

    return options;
}

void extra_field_options_free(extra_field_options_t *extra_field_options) {
    if (extra_field_options) {
        free(extra_field_options);
    }
}
