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

zip_flags_t get_flags(invocation_t *invocation) {
    argument_t *argument = NULL;
    zip_flags_t flags = default_flags;

    if ((argument = invocation_get_option(invocation, OPTION_CASE_INSENSITIVE))) {
        flags |= ZIP_FL_NOCASE;
    }
    if ((argument = invocation_get_option(invocation, OPTION_CASE_SENSITIVE))) {
        flags &= ~ZIP_FL_NOCASE;
    }
    if ((argument = invocation_get_option(invocation, OPTION_CHANGED))) {
        flags &= ~ZIP_FL_UNCHANGED;
    }
    if ((argument = invocation_get_option(invocation, OPTION_IGNORE_DIRECTORY))) {
        flags |= ZIP_FL_NODIR;
    }
    if ((argument = invocation_get_option(invocation, OPTION_NO_IGNORE_DIRECTORY))) {
        flags &= ~ZIP_FL_NODIR;
    }
    if ((argument = invocation_get_option(invocation, OPTION_ORIGINAL))) {
        flags |= ZIP_FL_UNCHANGED;
    }
    if ((argument = invocation_get_option(invocation, OPTION_ENCODING))) {
        flags &= ~(ZIP_FL_ENC_RAW | ZIP_FL_ENC_STRICT | ZIP_FL_ENC_CP437);
        flags |= argument->u32;
    }

    return flags;
}

bool default_flags_implementation(invocation_t *invocation, error_message_t *error_message) {
    default_flags = get_flags(invocation);

    if (default_flags & ZIP_FL_NOCASE) {
        printf("case-insensitive");
    }
    else {
        printf("case-sensitive");
    }
    if (default_flags & ZIP_FL_NODIR) {
        printf(" ignore-directory");
    }
    else {
        printf(" no-ignore-directory");
    }
    if (default_flags & ZIP_FL_UNCHANGED) {
        printf(" original");
    }
    else {
        printf(" changed");
    }
    if (default_flags & ZIP_FL_ENC_RAW) {
        printf(" encoding=raw");
    }
    else if (default_flags & ZIP_FL_ENC_STRICT) {
        printf(" encoding=strict");
    }
    else if (default_flags & ZIP_FL_ENC_CP437) {
        printf(" encoding=cp437");
    }
    else {
        printf(" encoding=guess");
    }
    printf("\n");

    return true;
}

option_definition_t default_flags_options[] = {FLAGS_OPTIONS};

COMMAND_NO_ARGUMENTS(default_flags, "print or change default flags");
