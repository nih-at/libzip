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

#include "zipsh.h" /* Include first so the necessary feature defines are set for the standard library headers. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


int get_archive_flags(invocation_t *invocation) {
    int flags = ZIP_CREATE;
    if (invocation_get_option(invocation, OPTION_READ_ONLY) != NULL) {
        flags |= ZIP_RDONLY;
    }
    if (invocation_get_option(invocation, OPTION_CHECK_CONSISTENCY) != NULL) {
        flags |= ZIP_CHECKCONS;
    }
    return flags;
}

bool open_archive(invocation_t *invocation, error_message_t *error_message) {
    int flags = get_archive_flags(invocation);
    int err;

    if (flags & ZIP_RDONLY) {
        drop_rights(0);
    }
    else {
        drop_rights_limit_writes(archive_name);
    }

    archive = zip_open(archive_name, flags, &err);
    if (archive == NULL) {
        zip_error_t error;
        zip_error_init_with_code(&error, err);
        error_message_set_format(error_message, "can't open zip archive '%s': %s", archive_name, zip_error_strerror(&error));
        zip_error_fini(&error);
        return false;
    }

    return true;
}

bool close_archive(error_message_t *error_message) {
    if (archive != NULL) {
        if (zip_close(archive) < 0) {
            error_message_set_format(error_message, "can't close zip archive '%s': %s", archive_name, zip_strerror(archive));
            zip_discard(archive);
            return false;
        }
    }
    return true;
}
