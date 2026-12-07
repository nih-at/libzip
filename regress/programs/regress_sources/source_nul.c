#include "regress_sources.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct source_nul {
    zip_error_t error;
    zip_uint64_t length;
    zip_uint64_t offset;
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

    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_CLOSE, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_STAT, ZIP_SOURCE_SEEK, ZIP_SOURCE_TELL, -1);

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
