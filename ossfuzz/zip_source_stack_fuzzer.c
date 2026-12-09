/*
  zip_source_stack_fuzzer.c -- fuzz stacked/composite zip_source objects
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
    None of the existing fuzzers stacks sources; they open the fuzz
    input directly from a single buffer (or file) source.  This harness
    builds composite source stacks from the fuzz input and opens the
    result read-only, exercising:

      - zip_source_window_create() (incl. its start/length validation
        against the lower layer's stat)
      - zip_source_layered_create() with a pass-through callback
      - zip_source_buffer_fragment_create() (multi-fragment buffers)
      - combinations (layered over window)

    These are the "functions of interest" with high complexity and no
    fuzzer coverage in the OSS-Fuzz project profile.

  Strategy:
    The variant and its parameters are picked from the last bytes of
    the input, so seed corpora (valid archives) keep their leading PK
    magic intact.  A buffer source over the whole input is the base of
    the stack; the selected wrapper chain is then opened with
    zip_open_from_source(ZIP_RDONLY) and read entry by entry.
*/

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <zip.h>

#include "zip_read_fuzzer_common.h"

static zip_int64_t
pass_through_cb(zip_source_t *src, void *ud, void *data, zip_uint64_t length, enum zip_source_cmd command) {
    (void)ud;
    return zip_source_pass_to_lower_layer(src, data, length, command);
}

#ifdef __cplusplus
extern "C" {
#endif

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    zip_error_t error;
    zip_source_t *base = NULL;
    zip_source_t *top = NULL;
    zip_t *za;
    uint8_t variant, p1, p2;
    /* base is still owned by us (not consumed by the stack) at the end */
    int base_held = 1;
    zip_buffer_fragment_t *frags = NULL;
    void **fragbufs = NULL;
    size_t nfrag = 0;
    size_t nalloc = 0;
    int frags_owned = 0;

    /* Variant and parameters come from the trailing bytes so that seed
       archives keep their leading bytes; 4 control bytes + some payload. */
    if (size < 8) {
        return 0;
    }
    variant = (uint8_t)(data[size - 1] % 5);
    p1 = data[size - 2];
    p2 = data[size - 3];

    zip_error_init(&error);

    base = zip_source_buffer_create(data, size, 0, &error);
    if (base == NULL) {
        zip_error_fini(&error);
        return 0;
    }

    switch (variant) {
    case 0: /* plain buffer source */
        top = base;
        base_held = 0;
        break;

    case 1: { /* window over the buffer */
        zip_uint64_t start = p1 % 16;
        zip_int64_t len;
        if (p2 & 1) {
            len = -1; /* to the end of the lower source */
        }
        else {
            len = (zip_int64_t)((size * (zip_uint64_t)p2) / 512u);
        }
        top = zip_source_window_create(base, start, len, &error);
        /* On success the window keeps its own reference (take_ownership
           is false), so we still own base and must free it separately.
           On failure base was not consumed either. */
        break;
    }

    case 2: { /* layered pass-through over the buffer */
        top = zip_source_layered_create(base, pass_through_cb, NULL, &error);
        if (top != NULL) {
            base_held = 0; /* the layered source took ownership of base */
        }
        break;
    }

    case 3: { /* buffer split into malloc'd fragments (freep = 1) */
        size_t i;
        nfrag = (size_t)(p1 % 4) + 1;
        frags = (zip_buffer_fragment_t *)calloc(nfrag, sizeof(*frags));
        fragbufs = (void **)calloc(nfrag, sizeof(*fragbufs));
        if (frags == NULL || fragbufs == NULL) {
            free(frags);
            free(fragbufs);
            frags = NULL;
            fragbufs = NULL;
            break;
        }
        for (i = 0; i < nfrag; i++) {
            size_t flen = size / nfrag + (i == nfrag - 1 ? size % nfrag : 0);
            void *buf = malloc(flen ? flen : 1);
            if (buf == NULL) {
                break;
            }
            memcpy(buf, data + i * (size / nfrag), flen);
            frags[i].data = (zip_uint8_t *)buf;
            frags[i].length = flen;
            fragbufs[i] = buf;
            nalloc++;
        }
        if (nalloc == nfrag) {
            top = zip_source_buffer_fragment_create(frags, nfrag, 1, &error);
            if (top != NULL) {
                frags_owned = 1; /* the source frees the fragment buffers */
            }
        }
        break;
    }

    case 4: { /* layered pass-through over a window */
        zip_uint64_t start = p1 % 16;
        zip_int64_t len;
        zip_source_t *window;
        if (p2 & 1) {
            len = -1;
        }
        else {
            len = (zip_int64_t)((size * (zip_uint64_t)p2) / 512u);
        }
        window = zip_source_window_create(base, start, len, &error);
        if (window == NULL) {
            break;
        }
        top = zip_source_layered_create(window, pass_through_cb, NULL, &error);
        if (top == NULL) {
            zip_source_free(window);
            break;
        }
        /* As in case 1, we still own base. */
        break;
    }
    }

    if (top != NULL) {
        za = zip_open_from_source(top, ZIP_RDONLY, &error);
        if (za != NULL) {
            /* fuzzer_read() closes or discards the archive, releasing
               the source reference taken by zip_open_from_source(). */
            fuzzer_read(za, &error, "secretpassword");
        }
        else {
            zip_source_free(top); /* open failed: we still own the stack */
            zip_error_fini(&error);
        }
    }
    else {
        zip_error_fini(&error);
    }

    if (!frags_owned) {
        size_t i;
        if (fragbufs != NULL) {
            for (i = 0; i < nalloc; i++) {
                free(fragbufs[i]);
            }
        }
    }
    free(frags);
    free(fragbufs);

    if (base_held) {
        zip_source_free(base);
    }

    return 0;
}

#ifdef __cplusplus
}
#endif
