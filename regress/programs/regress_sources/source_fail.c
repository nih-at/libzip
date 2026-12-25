#include "zipint.h"

#include "regress_sources.h"

#include <stdlib.h>

struct source_fail {
    zip_source_t *lower;
    zip_int64_t fail_commands;
    zip_error_t error;
};

typedef struct source_fail source_fail_t;


static zip_int64_t source_fail_cb(void *ud, void *data, zip_uint64_t length, zip_source_cmd_t command) {
    source_fail_t *ctx = (source_fail_t *)ud;
    zip_int64_t ret;

    if (command == ZIP_SOURCE_ERROR) {
        return zip_error_to_data(&ctx->error, data, length);
    }

    if (command == ZIP_SOURCE_FREE) {
        zip_source_free(ctx->lower);
        zip_error_fini(&ctx->error);
        free(ctx);
        return 0;
    }

    if (command == ZIP_SOURCE_SUPPORTS) {
        return zip_source_supports(ctx->lower);
    }

    if (ZIP_SOURCE_CHECK_SUPPORTED(ctx->fail_commands, command)) {
        zip_error_set(&ctx->error, ZIP_ER_CANCELLED, 0);
        return -1;
    }

    switch (command) {
    case ZIP_SOURCE_ACCEPT_EMPTY:
        return zip_source_accept_empty(ctx->lower) ? 1 : 0;

    case ZIP_SOURCE_AT_EOF:
        if ((ret = zip_source_at_eof(ctx->lower)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret;

    case ZIP_SOURCE_BEGIN_WRITE:
        if (zip_source_begin_write(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_BEGIN_WRITE_CLONING:
        if (zip_source_begin_write_cloning(ctx->lower, length) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_CLOSE:
        if (zip_source_close(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_COMMIT_WRITE:
        if (zip_source_commit_write(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_GET_DOS_TIME: {
        zip_dostime_t *dostime = ZIP_SOURCE_GET_ARGS(zip_dostime_t, data, length, &ctx->error);

        if (dostime == NULL) {
            return -1;
        }
        if ((ret = zip_source_get_dos_time(ctx->lower, dostime)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret == 0 ? 0 : (zip_int64_t)sizeof(*dostime);
    }

    case ZIP_SOURCE_GET_FILE_ATTRIBUTES: {
        zip_file_attributes_t *attributes = ZIP_SOURCE_GET_ARGS(zip_file_attributes_t, data, length, &ctx->error);

        if (attributes == NULL) {
            return -1;
        }
        if (zip_source_get_file_attributes(ctx->lower, attributes) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return (zip_int64_t)sizeof(*attributes);
    }

    case ZIP_SOURCE_OPEN:
        if (zip_source_open(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_REACHED_EOF:
        if (_zip_source_reached_eof(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_READ:
        if ((ret = zip_source_read(ctx->lower, data, length)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret;

    case ZIP_SOURCE_REMOVE:
        if (zip_source_remove(ctx->lower) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;

    case ZIP_SOURCE_ROLLBACK_WRITE:
        zip_source_rollback_write(ctx->lower);
        return 0;

    case ZIP_SOURCE_SEEK: {
        zip_source_args_seek_t *args = ZIP_SOURCE_GET_ARGS(zip_source_args_seek_t, data, length, &ctx->error);

        if (args == NULL) {
            return -1;
        }
        if (zip_source_seek(ctx->lower, args->offset, args->whence) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;
    }

    case ZIP_SOURCE_SEEK_WRITE: {
        zip_source_args_seek_t *args = ZIP_SOURCE_GET_ARGS(zip_source_args_seek_t, data, length, &ctx->error);

        if (args == NULL) {
            return -1;
        }
        if (zip_source_seek_write(ctx->lower, args->offset, args->whence) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return 0;
    }

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st = ZIP_SOURCE_GET_ARGS(zip_stat_t, data, length, &ctx->error);

        if (st == NULL) {
            return -1;
        }
        if (zip_source_stat(ctx->lower, st) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return (zip_int64_t)sizeof(*st);
    }

    case ZIP_SOURCE_TELL:
        if ((ret = zip_source_tell(ctx->lower)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret;

    case ZIP_SOURCE_TELL_WRITE:
        if ((ret = zip_source_tell_write(ctx->lower)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret;

    case ZIP_SOURCE_WRITE:
        if ((ret = zip_source_write(ctx->lower, data, length)) < 0) {
            zip_error_set_from_source(&ctx->error, ctx->lower);
            return -1;
        }
        return ret;

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}


zip_source_t *source_fail_create(zip_source_t *lower, zip_int64_t fail_commands, zip_error_t *error) {
    source_fail_t *ctx;
    zip_source_t *src;

    if (lower == NULL) {
        zip_error_set(error, ZIP_ER_INVAL, 0);
        return NULL;
    }

    if ((ctx = (source_fail_t *)malloc(sizeof(*ctx))) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return NULL;
    }

    zip_error_init(&ctx->error);
    ctx->lower = lower;
    ctx->fail_commands = fail_commands;

    if ((src = zip_source_function_create(source_fail_cb, ctx, error)) == NULL) {
        zip_error_fini(&ctx->error);
        free(ctx);
        return NULL;
    }

    zip_source_keep(lower);

    return src;
}
