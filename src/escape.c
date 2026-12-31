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

#include "escape.h"

#include <stdlib.h>
#include <string.h>

#include "compat.h"

/* Returns the length in bytes of the control character at the start of string, or 0 if there is none. */
static size_t control_character_length(const unsigned char *string, size_t length) {
    if (string[0] < 0x20 || string[0] == 0x7f) {
        return 1;
    }
    /* U+0080 to U+009F, some terminals treat them like an escape sequence. */
    if (length >= 2 && string[0] == 0xc2 && string[1] >= 0x80 && string[1] <= 0x9f) {
        return 2;
    }
    return 0;
}

char *escape_control_characters(const char *string, size_t length, const char *keep) {
    static const char digits[] = "0123456789abcdef";
    const unsigned char *in = (const unsigned char *)string;
    const unsigned char *end = in + length;
    char *escaped, *out;

    if (length > (SIZE_MAX - 1) / 4 || (escaped = (char *)malloc(length * 4 + 1)) == NULL) {
        return NULL;
    }

    out = escaped;
    while (in < end) {
        size_t n = control_character_length(in, (size_t)(end - in));

        if (n == 0 || (keep != NULL && in[0] != '\0' && strchr(keep, in[0]) != NULL)) {
            *out++ = (char)*in++;
            continue;
        }
        for (; n > 0; n--) {
            *out++ = '\\';
            *out++ = 'x';
            *out++ = digits[*in >> 4];
            *out++ = digits[*in & 0xf];
            in++;
        }
    }
    *out = '\0';

    return escaped;
}
