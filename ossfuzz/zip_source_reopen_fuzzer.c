/*
  zip_source_reopen_fuzzer.c -- fuzz reopening of layered sources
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
/*
  Coverage gap addressed:
    All other harnesses open each source exactly once and either read it
    to the end or not at all.  None of them closes a source after a
    partial read and opens it again, although layered sources that
    advertise ZIP_SOURCE_SUPPORTS_REOPEN (decryption, decompression, crc,
    window) must reset all of their per-open state on ZIP_SOURCE_OPEN and
    release it on ZIP_SOURCE_CLOSE / ZIP_SOURCE_FREE.  Mistakes there
    (state carried over from the previous open, resources allocated on
    every open but only freed at end of data) are invisible to the
    existing harnesses.

  Strategy:
    Open the fuzz input as a read-only archive and, for every entry,
    create a zip_source_zip.  Open it several times: first with short
    partial reads (lengths derived from the last input byte), then with
    an optional seek and a read to the end.  The archive is opened from
    the regression test data as seed corpus, so the encrypted seeds are
    tried with the passwords used there.
*/

#include <stdint.h>
#include <stddef.h>

#include <zip.h>

static const char *PASSWORDS[] = {"fuzzpw", "foofoofoo", "no-entropy", "password", NULL};

#define MAX_ENTRIES 16
#define ROUNDS 3

static zip_source_t *
create_source(zip_t *za, zip_uint64_t idx) {
    int i;

    for (i = 0; PASSWORDS[i] != NULL; i++) {
        zip_error_t error;
        zip_source_t *src;

        zip_error_init(&error);
        src = zip_source_zip_file_create(za, idx, 0, 0, -1, PASSWORDS[i], &error);
        zip_error_fini(&error);
        if (src == NULL) {
            return NULL;
        }
        /* Wrong passwords are only detected when the source is opened. */
        if (zip_source_open(src) == 0) {
            zip_source_close(src);
            return src;
        }
        zip_source_free(src);
    }

    return NULL;
}

static void
exercise(zip_source_t *src, zip_uint8_t knob) {
    char buf[4096];
    int round;

    for (round = 0; round < ROUNDS; round++) {
        if (zip_source_open(src) < 0) {
            return;
        }
        if (round < ROUNDS - 1) {
            /* Partial read: leave the source in the middle of the data. */
            zip_uint64_t length = (zip_uint64_t)((knob >> (2 * round)) & 3) * 512 + 1;
            (void)zip_source_read(src, buf, length);
        }
        else {
            if (knob & 0x80) {
                /* Fails for sources that don't support seeking, which is fine. */
                (void)zip_source_seek(src, (zip_int64_t)(knob & 0x3f), SEEK_SET);
            }
            while (zip_source_read(src, buf, sizeof(buf)) > 0) {
                ;
            }
        }
        zip_source_close(src);
    }
}

#ifdef __cplusplus
extern "C" {
#endif

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;
    zip_int64_t n, i;
    zip_uint8_t knob;

    knob = size > 0 ? data[size - 1] : 0;

    zip_error_init(&error);

    src = zip_source_buffer_create(data, size, 0, &error);
    if (src == NULL) {
        zip_error_fini(&error);
        return 0;
    }

    za = zip_open_from_source(src, ZIP_RDONLY, &error);
    if (za == NULL) {
        zip_source_free(src);
        zip_error_fini(&error);
        return 0;
    }
    zip_error_fini(&error);

    n = zip_get_num_entries(za, 0);
    for (i = 0; i < n && i < MAX_ENTRIES; i++) {
        zip_source_t *entry_src = create_source(za, (zip_uint64_t)i);

        if (entry_src == NULL) {
            continue;
        }
        exercise(entry_src, knob);
        zip_source_free(entry_src);
    }

    zip_discard(za);
    return 0;
}

#ifdef __cplusplus
}
#endif
