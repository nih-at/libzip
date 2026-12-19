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

#include "regress_sources.h"

#include "common.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct source_nul {
    zip_error_t error;
    zip_uint64_t length;
    zip_uint64_t offset;

    zip_uint64_t write_offset;
    zip_uint64_t write_length;
};

typedef struct source_nul source_nul_t;


static zip_int64_t source_nul_cb(void *ud, void *data, zip_uint64_t length, zip_source_cmd_t command) {
    source_nul_t *ctx = (source_nul_t *)ud;

    switch (command) {
    case ZIP_SOURCE_CLOSE:
        return 0;

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, length);

    case ZIP_SOURCE_FREE:
        free(ctx);
        return 0;

    case ZIP_SOURCE_OPEN:
        ctx->offset = 0;
        return 0;

    case ZIP_SOURCE_READ:
        if (length > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }

        if (length > ctx->length - ctx->offset) {
            length = ctx->length - ctx->offset;
        }

        memset(data, 0, length);
        ctx->offset += length;
        return (zip_int64_t)length;

    case ZIP_SOURCE_SEEK: {
        zip_int64_t _new_offset = zip_source_seek_compute_offset(ctx->offset, ctx->length, data, length, &ctx->error);
        if (_new_offset < 0) {
            return -1;
        }

        ctx->offset = _new_offset;
        return 0;
    }

    case ZIP_SOURCE_TELL:
        if (ctx->offset > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_SEEK, EFBIG);
            return -1;
        }
        return (zip_int64_t)ctx->offset;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st = ZIP_SOURCE_GET_ARGS(zip_stat_t, data, length, &ctx->error);

        if (st == NULL) {
            return -1;
        }

        st->valid |= ZIP_STAT_SIZE;
        st->size = ctx->length;

        return 0;
    }

    case ZIP_SOURCE_AT_EOF:
        return ctx->offset == ctx->length;

    case ZIP_SOURCE_BEGIN_WRITE:
        ctx->write_offset = 0;
        ctx->write_length = 0;
        return 0;

    case ZIP_SOURCE_BEGIN_WRITE_CLONING:
        if (length > ctx->length) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        ctx->write_offset = length;
        ctx->write_length = length;
        return 0;

    case ZIP_SOURCE_WRITE: {
        zip_uint64_t i;
        zip_uint8_t *p = (zip_uint8_t *)data;

        for (i = 0; i < length; i++) {
            if (p[i] != 0) {
                zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
                return -1;
            }
        }
        if (!ASSIGN_UNSIGNED_ADD_FITS(ctx->write_offset, ctx->write_offset, length)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        if (ctx->write_offset > ctx->write_length) {
            ctx->write_length = ctx->write_offset;
        }
        return (zip_int64_t)length;
    }

    case ZIP_SOURCE_SEEK_WRITE: {
        zip_int64_t _new_offset = zip_source_seek_compute_offset(ctx->write_offset, ctx->write_length, data, length, &ctx->error);
        if (_new_offset < 0) {
            return -1;
        }

        ctx->write_offset = _new_offset;
        return 0;
    }

    case ZIP_SOURCE_TELL_WRITE:
        if (ctx->write_offset > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_SEEK, EFBIG);
            return -1;
        }
        return (zip_int64_t)ctx->write_offset;

    case ZIP_SOURCE_COMMIT_WRITE:
        ctx->length = ctx->write_length;
        return 0;

    case ZIP_SOURCE_ROLLBACK_WRITE:
        return 0;

    case ZIP_SOURCE_REMOVE:
        ctx->length = 0;
        return 0;

    case ZIP_SOURCE_REACHED_EOF:
        if (ctx->offset < ctx->length) {
            zip_error_set(&ctx->error, ZIP_ER_DATA_LENGTH, 0);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_SUPPORTS:
        return ZIP_SOURCE_SUPPORTS_WRITABLE | zip_source_make_command_bitmap(ZIP_SOURCE_SUPPORTS_REOPEN, ZIP_SOURCE_REACHED_EOF, ZIP_SOURCE_BEGIN_WRITE_CLONING, -1);

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}

zip_source_t *source_nul(zip_t *zs, zip_uint64_t length) {
    return source_nul_create(length, zip_get_error(zs));
}

zip_source_t *source_nul_create(zip_uint64_t length, zip_error_t *error) {
    source_nul_t *ctx;
    zip_source_t *src;

    if ((ctx = (source_nul_t *)malloc(sizeof(*ctx))) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return NULL;
    }

    zip_error_init(&ctx->error);
    ctx->length = length;
    ctx->offset = 0;

    if ((src = zip_source_function_create(source_nul_cb, ctx, error)) == NULL) {
        free(ctx);
        return NULL;
    }

    return src;
}
