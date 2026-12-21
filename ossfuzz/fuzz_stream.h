/*
  fuzz_stream.h -- simple cursor over the fuzz input used to drive fuzz operations
  Copyright (C) 2023-2026 Dieter Baron and Thomas Klausner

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
#ifndef FUZZ_STREAM_H
#define FUZZ_STREAM_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *p;
    size_t len;
    size_t pos;
} stream_t;

static inline uint8_t
u8(stream_t *s) {
    return s->pos < s->len ? s->p[s->pos++] : 0;
}

static inline uint16_t
u16(stream_t *s) {
    uint16_t v = u8(s);
    v = (uint16_t)(v | ((uint16_t)u8(s) << 8));
    return v;
}

static inline uint32_t
u32(stream_t *s) {
    uint32_t v = u16(s);
    return v | ((uint32_t)u16(s) << 16);
}

/* Consume up to max bytes from the stream, returning a pointer and length. */
static inline const uint8_t *
take(stream_t *s, size_t max, size_t *out_len) {
    size_t avail = s->len - s->pos;
    size_t n = max;
    if (n > avail) {
        n = avail;
    }
    const uint8_t *r = s->p + s->pos;
    s->pos += n;
    *out_len = n;
    return r;
}

#endif /* FUZZ_STREAM_H */
