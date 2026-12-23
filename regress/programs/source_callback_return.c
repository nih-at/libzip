/*
  source_callback_return.c -- regress callback return value validation
  Copyright (C) 2026 Muhammad Sulaiman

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

#include <stdio.h>
#include <string.h>

#include "zip.h"

struct ctx {
    zip_error_t error;
    int over_report;
};

static zip_int64_t
callback(void *ud, void *data, zip_uint64_t length, zip_source_cmd_t command) {
    struct ctx *ctx = (struct ctx *)ud;

    switch (command) {
    case ZIP_SOURCE_OPEN:
    case ZIP_SOURCE_CLOSE:
    case ZIP_SOURCE_BEGIN_WRITE:
    case ZIP_SOURCE_COMMIT_WRITE:
    case ZIP_SOURCE_ROLLBACK_WRITE:
        return 0;

    case ZIP_SOURCE_READ:
        memset(data, 'x', (size_t)length);
        /* A buggy callback claiming more bytes than the buffer holds. */
        return (zip_int64_t)length + (ctx->over_report ? 1 : 0);

    case ZIP_SOURCE_WRITE:
        return (zip_int64_t)length + (ctx->over_report ? 1 : 0);

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, length);

    case ZIP_SOURCE_FREE:
        return 0;

    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_CLOSE, ZIP_SOURCE_BEGIN_WRITE, ZIP_SOURCE_WRITE, ZIP_SOURCE_COMMIT_WRITE, ZIP_SOURCE_ROLLBACK_WRITE, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, -1);

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

static zip_source_t *
make_source(struct ctx *ctx, int over_report) {
    zip_error_t error;
    zip_source_t *src;

    zip_error_init(&ctx->error);
    ctx->over_report = over_report;
    zip_error_init(&error);
    src = zip_source_function_create(callback, ctx, &error);
    if (src == NULL) {
        fprintf(stderr, "can't create source: %s\n", zip_error_strerror(&error));
    }
    zip_error_fini(&error);
    return src;
}

int
main(int argc, char *argv[]) {
    struct ctx ctx;
    zip_source_t *src;
    char buf[16];

    (void)argc;
    (void)argv;

    /* Over-reporting READ must fail cleanly. */
    if ((src = make_source(&ctx, 1)) == NULL) {
        return 1;
    }
    if (zip_source_open(src) < 0 || zip_source_read(src, buf, sizeof(buf)) != -1) {
        fprintf(stderr, "over-reporting READ was not rejected\n");
        zip_source_free(src);
        return 1;
    }
    zip_source_free(src);
    zip_error_fini(&ctx.error);

    /* Over-reporting WRITE must fail cleanly. */
    if ((src = make_source(&ctx, 1)) == NULL) {
        return 1;
    }
    if (zip_source_begin_write(src) < 0 || zip_source_write(src, buf, sizeof(buf)) != -1) {
        fprintf(stderr, "over-reporting WRITE was not rejected\n");
        zip_source_free(src);
        return 1;
    }
    zip_source_free(src);
    zip_error_fini(&ctx.error);

    /* A well-behaved callback keeps working. */
    if ((src = make_source(&ctx, 0)) == NULL) {
        return 1;
    }
    if (zip_source_open(src) < 0 || zip_source_read(src, buf, sizeof(buf)) != (zip_int64_t)sizeof(buf)) {
        fprintf(stderr, "valid READ failed\n");
        zip_source_free(src);
        return 1;
    }
    zip_source_free(src);
    zip_error_fini(&ctx.error);

    return 0;
}
