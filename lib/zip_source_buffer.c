/*
  zip_source_buffer.c -- create zip data source from buffer
  Copyright (C) 1999-2026 Dieter Baron and Thomas Klausner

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

#include "zipint.h"

#include <stdlib.h>
#include <string.h>

#ifndef WRITE_FRAGMENT_SIZE
#define WRITE_FRAGMENT_SIZE (64 * 1024)
#endif


struct buffer_fragment {
    zip_uint8_t *data;
    zip_uint64_t end; /* offset one past the last byte in the fragment */
    bool free_data;   /* whether to free data when freeing fragment */
};
typedef struct buffer_fragment buffer_fragment_t;

struct buffer {
    buffer_fragment_t *fragments; /* non-empty fragments with strictly increasing ends */
    zip_uint64_t nfragments;
    zip_uint64_t fragments_capacity; /* allocated slots in fragments */

    struct buffer *shared_buffer; /* buffer fragments are shared with */

    zip_uint64_t size;             /* size of buffer */
    zip_uint64_t offset;           /* current offset in buffer */
    zip_uint64_t current_fragment; /* fragment containing offset, or nfragments if offset is past the last fragment */
};

typedef struct buffer buffer_t;

struct read_data {
    zip_error_t error;
    time_t mtime;
    zip_file_attributes_t attributes;
    buffer_t *in;
    buffer_t *out;
};

typedef struct read_data read_data_t;

static read_data_t *read_data_new(void);
static void read_data_free(read_data_t *ctx, bool success);

#define buffer_capacity(buffer) ((buffer)->nfragments == 0 ? 0 : (buffer)->fragments[(buffer)->nfragments - 1].end)

#define buffer_fragment_data(buffer, index) (buffer->fragments[(index)].data)
#define buffer_fragment_start(buffer, index) ((index) == 0 ? 0 : (buffer)->fragments[(index) - 1].end)
#define buffer_fragment_end(buffer, index) (buffer->fragments[(index)].end)
#define buffer_fragment_length(buffer, index) (buffer_fragment_end(buffer, index) - buffer_fragment_start(buffer, index))
#define buffer_size(buffer) ((buffer)->size)

static zip_int64_t buffer_at_eof(const buffer_t *buffer);
static buffer_t *buffer_clone(buffer_t *buffer, zip_uint64_t length, zip_error_t *error);

/**
 * Find the fragment containing the byte at the given offset.
 *
 * @param buffer The buffer to search.
 * @param offset The offset of the byte to find.
 * @return The index of the fragment containing the byte, or buffer->nfragments if no such fragment exists.
 */
static zip_uint64_t buffer_find_fragment(const buffer_t *buffer, zip_uint64_t offset);

static void buffer_free(buffer_t *buffer, bool success);
static bool buffer_grow_fragments(buffer_t *buffer, zip_uint64_t capacity, zip_error_t *error);
static bool buffer_is_fragment_shared(const buffer_t *buffer, zip_uint64_t fragment_index);
static bool buffer_make_fragment_writable(buffer_t *buffer, zip_uint64_t fragment_index, zip_error_t *error);
static buffer_t *buffer_new(const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int free_data, zip_error_t *error);
static zip_int64_t buffer_read(buffer_t *buffer, zip_uint8_t *data, zip_uint64_t length);
static int buffer_seek(buffer_t *buffer, void *data, zip_uint64_t len, zip_error_t *error);
static zip_int64_t buffer_write(buffer_t *buffer, const zip_uint8_t *data, zip_uint64_t length, zip_error_t *);

static zip_int64_t read_data(void *, void *, zip_uint64_t, zip_source_cmd_t);

zip_source_t *zip_source_buffer_with_attributes_create(const void *data, zip_uint64_t len, int freep, zip_file_attributes_t *attributes, zip_error_t *error);
zip_source_t *zip_source_buffer_fragment_with_attributes_create(const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int freep, zip_file_attributes_t *attributes, zip_error_t *error);


ZIP_EXTERN zip_source_t *zip_source_buffer(zip_t *za, const void *data, zip_uint64_t len, int freep) {
    if (za == NULL) {
        return NULL;
    }

    return zip_source_buffer_with_attributes_create(data, len, freep, NULL, &za->error);
}


ZIP_EXTERN zip_source_t *zip_source_buffer_create(const void *data, zip_uint64_t len, int freep, zip_error_t *error) {
    return zip_source_buffer_with_attributes_create(data, len, freep, NULL, error);
}


zip_source_t *zip_source_buffer_with_attributes_create(const void *data, zip_uint64_t len, int freep, zip_file_attributes_t *attributes, zip_error_t *error) {
    zip_buffer_fragment_t fragment;

    if (data == NULL) {
        if (len > 0) {
            zip_error_set(error, ZIP_ER_INVAL, 0);
            return NULL;
        }

        return zip_source_buffer_fragment_with_attributes_create(NULL, 0, freep, attributes, error);
    }

    fragment.data = (zip_uint8_t *)data;
    fragment.length = len;

    return zip_source_buffer_fragment_with_attributes_create(&fragment, 1, freep, attributes, error);
}


ZIP_EXTERN zip_source_t *zip_source_buffer_fragment(zip_t *za, const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int freep) {
    if (za == NULL) {
        return NULL;
    }

    return zip_source_buffer_fragment_with_attributes_create(fragments, nfragments, freep, NULL, &za->error);
}


ZIP_EXTERN zip_source_t *zip_source_buffer_fragment_create(const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int freep, zip_error_t *error) {
    return zip_source_buffer_fragment_with_attributes_create(fragments, nfragments, freep, NULL, error);
}

zip_source_t *zip_source_buffer_fragment_with_attributes_create(const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int freep, zip_file_attributes_t *attributes, zip_error_t *error) {
    read_data_t *ctx;
    zip_source_t *zs;
    buffer_t *buffer;
    zip_uint64_t i;

    if (fragments == NULL && nfragments > 0) {
        zip_error_set(error, ZIP_ER_INVAL, 0);
        return NULL;
    }

    if ((buffer = buffer_new(fragments, nfragments, freep, error)) == NULL) {
        return NULL;
    }

    if ((ctx = read_data_new()) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        buffer_free(buffer, false);
        return NULL;
    }

    ctx->in = buffer;
    if (attributes) {
        (void)memcpy_s(&ctx->attributes, sizeof(ctx->attributes), attributes, sizeof(ctx->attributes));
    }

    if ((zs = zip_source_function_create(read_data, ctx, error)) == NULL) {
        read_data_free(ctx, false);
        return NULL;
    }

    if (freep) {
        /* We don't keep zero length fragments, so their data is no longer needed once the source is created. */
        for (i = 0; i < nfragments; i++) {
            if (fragments[i].length == 0 && fragments[i].data != NULL) {
                free(fragments[i].data);
            }
        }
    }

    return zs;
}


zip_source_t *zip_source_buffer_with_attributes(zip_t *za, const void *data, zip_uint64_t len, int freep, zip_file_attributes_t *attributes) {
    return zip_source_buffer_with_attributes_create(data, len, freep, attributes, &za->error);
}

static zip_int64_t read_data(void *state, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    read_data_t *ctx = (read_data_t *)state;

    switch (cmd) {
    case ZIP_SOURCE_AT_EOF:
        return buffer_at_eof(ctx->in);

    case ZIP_SOURCE_BEGIN_WRITE:
        if ((ctx->out = buffer_new(NULL, 0, 0, &ctx->error)) == NULL) {
            return -1;
        }
        ctx->out->offset = 0;
        ctx->out->current_fragment = 0;
        return 0;

    case ZIP_SOURCE_BEGIN_WRITE_CLONING:
        if ((ctx->out = buffer_clone(ctx->in, len, &ctx->error)) == NULL) {
            return -1;
        }
        ctx->out->offset = len;
        ctx->out->current_fragment = ctx->out->nfragments;
        return 0;

    case ZIP_SOURCE_CLOSE:
        return 0;

    case ZIP_SOURCE_COMMIT_WRITE:
        buffer_free(ctx->in, true);
        ctx->in = ctx->out;
        ctx->out = NULL;
        return 0;

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&ctx->error, data, len);

    case ZIP_SOURCE_FREE:
        read_data_free(ctx, true);
        return 0;

    case ZIP_SOURCE_GET_FILE_ATTRIBUTES: {
        if (len < sizeof(ctx->attributes)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }

        (void)memcpy_s(data, sizeof(ctx->attributes), &ctx->attributes, sizeof(ctx->attributes));

        return sizeof(ctx->attributes);
    }

    case ZIP_SOURCE_OPEN:
        ctx->in->offset = 0;
        ctx->in->current_fragment = 0;
        return 0;

    case ZIP_SOURCE_READ:
        if (len > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        return buffer_read(ctx->in, data, len);

    case ZIP_SOURCE_REMOVE: {
        buffer_t *empty = buffer_new(NULL, 0, 0, &ctx->error);
        if (empty == NULL) {
            return -1;
        }

        buffer_free(ctx->in, true);
        ctx->in = empty;
        return 0;
    }

    case ZIP_SOURCE_ROLLBACK_WRITE:
        buffer_free(ctx->out, true);
        ctx->out = NULL;
        return 0;

    case ZIP_SOURCE_SEEK:
        return buffer_seek(ctx->in, data, len, &ctx->error);

    case ZIP_SOURCE_SEEK_WRITE:
        return buffer_seek(ctx->out, data, len, &ctx->error);

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st;

        if (len < sizeof(*st)) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }

        st = (zip_stat_t *)data;

        zip_stat_init(st);
        st->mtime = ctx->mtime;
        st->size = ctx->in->size;
        st->comp_size = st->size;
        st->comp_method = ZIP_CM_STORE;
        st->encryption_method = ZIP_EM_NONE;
        st->valid = ZIP_STAT_MTIME | ZIP_STAT_SIZE | ZIP_STAT_COMP_SIZE | ZIP_STAT_COMP_METHOD | ZIP_STAT_ENCRYPTION_METHOD;

        return sizeof(*st);
    }

    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_AT_EOF, ZIP_SOURCE_GET_FILE_ATTRIBUTES, ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_CLOSE, ZIP_SOURCE_STAT, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, ZIP_SOURCE_SEEK, ZIP_SOURCE_TELL, ZIP_SOURCE_BEGIN_WRITE, ZIP_SOURCE_BEGIN_WRITE_CLONING, ZIP_SOURCE_COMMIT_WRITE, ZIP_SOURCE_REMOVE, ZIP_SOURCE_ROLLBACK_WRITE, ZIP_SOURCE_SEEK_WRITE, ZIP_SOURCE_TELL_WRITE, ZIP_SOURCE_WRITE, ZIP_SOURCE_SUPPORTS_REOPEN, -1);

    case ZIP_SOURCE_TELL:
        if (ctx->in->offset > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_TELL, EOVERFLOW);
            return -1;
        }
        return (zip_int64_t)ctx->in->offset;


    case ZIP_SOURCE_TELL_WRITE:
        if (ctx->out->offset > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_TELL, EOVERFLOW);
            return -1;
        }
        return (zip_int64_t)ctx->out->offset;

    case ZIP_SOURCE_WRITE:
        if (len > ZIP_INT64_MAX) {
            zip_error_set(&ctx->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        return buffer_write(ctx->out, data, len, &ctx->error);

    default:
        zip_error_set(&ctx->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}


static buffer_t *buffer_clone(buffer_t *buffer, zip_uint64_t offset, zip_error_t *error) {
    zip_uint64_t fragment, waste;
    buffer_t *clone;
    size_t i;

    if (offset == 0) {
        return buffer_new(NULL, 0, 1, error);
    }

    /* Find the last byte of the prefix, even when it ends on a boundary. */
    if (offset > buffer->size || (fragment = buffer_find_fragment(buffer, offset - 1)) == buffer->nfragments) {
        zip_error_set(error, ZIP_ER_INVAL, 0);
        return NULL;
    }
    if (buffer->shared_buffer != NULL) {
        zip_error_set(error, ZIP_ER_INUSE, 0);
        return NULL;
    }

    waste = buffer_fragment_end(buffer, fragment) - offset;
    if (waste > offset) {
        zip_error_set(error, ZIP_ER_OPNOTSUPP, 0);
        return NULL;
    }

    if ((clone = buffer_new(NULL, 0, 1, error)) == NULL) {
        return NULL;
    }
    if (!buffer_grow_fragments(clone, fragment + 1, error)) {
        buffer_free(clone, false);
        return NULL;
    }

    for (i = 0; i <= fragment; i++) {
        clone->fragments[i] = buffer->fragments[i];
    }

#ifndef __clang_analyzer__
    /* clone->fragments can't be null, since it was created with at least one fragment */
    clone->fragments[fragment].end = offset;
#endif
    clone->nfragments = fragment + 1;
    clone->size = offset;

    buffer->shared_buffer = clone;
    clone->shared_buffer = buffer;

    return clone;
}


static zip_uint64_t buffer_find_fragment(const buffer_t *buffer, zip_uint64_t offset) {
    zip_uint64_t low, high, mid;

    if (offset >= buffer_capacity(buffer)) {
        return buffer->nfragments;
    }

    low = 0;
    high = buffer->nfragments - 1;

    while (low < high) {
        mid = (high - low) / 2 + low;
        if (buffer_fragment_start(buffer, mid) > offset) {
            high = mid - 1;
        }
        else if (buffer_fragment_end(buffer, mid) > offset) {
            return mid;
        }
        else {
            low = mid + 1;
        }
    }

    return low;
}


static void buffer_free(buffer_t *buffer, bool success) {
    zip_uint64_t i;

    if (buffer == NULL) {
        return;
    }

    if (success) {
        for (i = 0; i < buffer->nfragments; i++) {
            if (buffer->fragments[i].free_data && !buffer_is_fragment_shared(buffer, i)) {
                free(buffer->fragments[i].data);
            }
        }
    }
    if (buffer->shared_buffer != NULL) {
        buffer->shared_buffer->shared_buffer = NULL;
    }
    free(buffer->fragments);
    free(buffer);
}


static bool buffer_grow_fragments(buffer_t *buffer, zip_uint64_t capacity, zip_error_t *error) {
    buffer_fragment_t *fragments;

    if (capacity <= buffer->fragments_capacity) {
        return true;
    }

    if ((fragments = ZIP_REALLOC(buffer->fragments, buffer->fragments_capacity, capacity - buffer->fragments_capacity, error)) == NULL) {
        return false;
    }
    buffer->fragments = fragments;

    return true;
}


static buffer_t *buffer_new(const zip_buffer_fragment_t *fragments, zip_uint64_t nfragments, int free_data, zip_error_t *error) {
    buffer_t *buffer;

    if ((buffer = malloc(sizeof(*buffer))) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return NULL;
    }

    buffer->offset = 0;
    buffer->current_fragment = 0;
    buffer->size = 0;
    buffer->fragments = NULL;
    buffer->nfragments = 0;
    buffer->fragments_capacity = 0;
    buffer->shared_buffer = NULL;

    if (nfragments > 0) {
        zip_uint64_t i, j, offset;

        if (!buffer_grow_fragments(buffer, nfragments, error)) {
            buffer_free(buffer, false);
            return NULL;
        }

        offset = 0;
        for (i = 0, j = 0; i < nfragments; i++) {
            if (fragments[i].length == 0) {
                continue;
            }
            if (fragments[i].data == NULL) {
                zip_error_set(error, ZIP_ER_INVAL, 0);
                buffer_free(buffer, false);
                return NULL;
            }
            if (!ASSIGN_UNSIGNED_ADD_FITS(offset, offset, fragments[i].length)) {
                zip_error_set(error, ZIP_ER_INVAL, 0);
                buffer_free(buffer, false);
                return NULL;
            }
            buffer->fragments[j].data = fragments[i].data;
            buffer->fragments[j].end = offset;
            buffer->fragments[j].free_data = free_data;
            j++;
        }
        buffer->nfragments = j;
        buffer->size = offset;
    }

    return buffer;
}

static zip_int64_t buffer_at_eof(const buffer_t *buffer) {
    return buffer->offset == buffer->size;
}

static zip_int64_t buffer_read(buffer_t *buffer, zip_uint8_t *data, zip_uint64_t length) {
    zip_uint64_t n, i;

    length = ZIP_MIN(length, buffer->size - buffer->offset);

    if (length == 0 || buffer->current_fragment == buffer->nfragments) {
        return 0;
    }
    if (length > ZIP_INT64_MAX) {
        return -1;
    }

    i = buffer->current_fragment;
    n = 0;
    while (n < length) {
        zip_uint64_t position = buffer->offset + n;
        zip_uint64_t fragment_offset = position - buffer_fragment_start(buffer, i);
        zip_uint64_t available = buffer_fragment_end(buffer, i) - position;
        zip_uint64_t left = ZIP_MIN(length - n, available);
#if ZIP_UINT64_MAX > SIZE_MAX
        left = ZIP_MIN(left, SIZE_MAX);
#endif

        (void)memcpy_s(data + n, (size_t)left, buffer_fragment_data(buffer, i) + fragment_offset, (size_t)left);

        if (left == available) {
            i++;
        }
        n += left;
    }

    buffer->offset += n;
    buffer->current_fragment = i;
    return (zip_int64_t)n;
}


static int buffer_seek(buffer_t *buffer, void *data, zip_uint64_t len, zip_error_t *error) {
    zip_int64_t new_offset = zip_source_seek_compute_offset(buffer->offset, buffer->size, data, len, error);

    if (new_offset < 0) {
        return -1;
    }

    buffer->offset = (zip_uint64_t)new_offset;
    buffer->current_fragment = buffer_find_fragment(buffer, buffer->offset);
    return 0;
}


static zip_int64_t buffer_write(buffer_t *buffer, const zip_uint8_t *data, zip_uint64_t length, zip_error_t *error) {
    zip_uint64_t copied, i, capacity;

    if (length == 0) {
        return 0;
    }

    if (!UNSIGNED_ADD_THREE_FITS(buffer->offset, length, WRITE_FRAGMENT_SIZE - 1)) {
        zip_error_set(error, ZIP_ER_INVAL, 0);
        return -1;
    }

    /* grow buffer if needed */
    capacity = buffer_capacity(buffer);
    if (buffer->offset + length > capacity) {
        zip_uint64_t additional_fragments = (buffer->offset + length - capacity + WRITE_FRAGMENT_SIZE - 1) / WRITE_FRAGMENT_SIZE;
        zip_uint64_t needed_fragments;

        if (!ASSIGN_UNSIGNED_ADD_FITS(needed_fragments, buffer->nfragments, additional_fragments)) {
            zip_error_set(error, ZIP_ER_MEMORY, 0);
            return -1;
        }

        if (needed_fragments > buffer->fragments_capacity) {
            zip_uint64_t new_capacity = buffer->fragments_capacity;

            if (new_capacity == 0) {
                new_capacity = 16;
            }
            while (new_capacity < needed_fragments) {
                if (new_capacity > ZIP_UINT64_MAX / 2) {
                    new_capacity = needed_fragments;
                    break;
                }
                new_capacity *= 2;
            }

            if (!buffer_grow_fragments(buffer, new_capacity, error)) {
                return -1;
            }
        }

        while (buffer->nfragments < needed_fragments) {
            if ((buffer->fragments[buffer->nfragments].data = malloc(WRITE_FRAGMENT_SIZE)) == NULL) {
                zip_error_set(error, ZIP_ER_MEMORY, 0);
                return -1;
            }
            capacity += WRITE_FRAGMENT_SIZE;
            buffer->fragments[buffer->nfragments].end = capacity;
            buffer->fragments[buffer->nfragments].free_data = true;
            buffer->nfragments++;
        }
    }

    /* Allocate copies of all affected shared fragments before changing data. */
    if (buffer->shared_buffer != NULL && length > 0) {
        zip_uint64_t end = buffer->offset + length;
        zip_uint64_t shared_fragments = ZIP_MIN(buffer->nfragments, buffer->shared_buffer->nfragments);

        for (i = buffer->current_fragment; i < shared_fragments && buffer_fragment_start(buffer, i) < end; i++) {
            if (!buffer_make_fragment_writable(buffer, i, error)) {
                return -1;
            }
        }
    }

    i = buffer->current_fragment;
    copied = 0;
    while (copied < length) {
        zip_uint64_t position = buffer->offset + copied;
        zip_uint64_t fragment_offset = position - buffer_fragment_start(buffer, i);
        zip_uint64_t available = buffer_fragment_end(buffer, i) - position;
        zip_uint64_t n = ZIP_MIN(length - copied, available);
#if ZIP_UINT64_MAX > SIZE_MAX
        n = ZIP_MIN(n, SIZE_MAX);
#endif

        (void)memcpy_s(buffer_fragment_data(buffer, i) + fragment_offset, (size_t)n, data + copied, (size_t)n);

        if (n == available) {
            i++;
        }
        copied += n;
    }

    buffer->offset += copied;
    buffer->current_fragment = i;
    if (buffer->offset > buffer->size) {
        buffer->size = buffer->offset;
    }

    return (zip_int64_t)copied;
}


static bool buffer_is_fragment_shared(const buffer_t *buffer, zip_uint64_t fragment_index) {
    if (buffer->shared_buffer == NULL) {
        return false;
    }

    if (fragment_index >= buffer->shared_buffer->nfragments) {
        return false;
    }

    return buffer_fragment_data(buffer, fragment_index) == buffer_fragment_data(buffer->shared_buffer, fragment_index);
}


static bool buffer_make_fragment_writable(buffer_t *buffer, zip_uint64_t fragment_index, zip_error_t *error) {
    zip_uint64_t length;
    zip_uint8_t *new_data;

    if (!buffer_is_fragment_shared(buffer, fragment_index)) {
        return true;
    }

    length = buffer_fragment_length(buffer, fragment_index);
#if ZIP_UINT64_MAX > SIZE_MAX
    if (length > SIZE_MAX) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return false;
    }
#endif
    if ((new_data = malloc((size_t)length)) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return false;
    }

    (void)memcpy_s(new_data, (size_t)length, buffer_fragment_data(buffer, fragment_index), (size_t)length);

    /* Since the fragment was shared, we don't need to free the old data. */
    buffer->fragments[fragment_index].data = new_data;
    buffer->fragments[fragment_index].free_data = true;

    return true;
}

static read_data_t *read_data_new(void) {
    read_data_t *ctx = (read_data_t *)malloc(sizeof(read_data_t));
    if (ctx == NULL) {
        return NULL;
    }

    zip_error_init(&ctx->error);
    ctx->in = NULL;
    ctx->out = NULL;
    ctx->mtime = time(NULL);
    zip_file_attributes_init(&ctx->attributes);
    return ctx;
}

static void read_data_free(read_data_t *ctx, bool success) {
    if (ctx == NULL) {
        return;
    }

    zip_error_fini(&ctx->error);
    buffer_free(ctx->in, success);
    buffer_free(ctx->out, true);
    /* TODO: attributes */

    free(ctx);
}
