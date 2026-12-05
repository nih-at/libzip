/*
  source_seek.c -- regress source seek edge cases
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

#include <stdio.h>

#include "zip.h"

static int
test_unknown_length_window(void) {
    zip_error_t error;
    zip_source_t *base, *window;
    char data[] = "0123456789";
    char c;

    zip_error_init(&error);

    if ((base = zip_source_buffer_create(data, sizeof(data) - 1, 0, &error)) == NULL) {
        fprintf(stderr, "can't create buffer source: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        return -1;
    }
    if ((window = zip_source_window_create(base, 5, -1, &error)) == NULL) {
        fprintf(stderr, "can't create window source: %s\n", zip_error_strerror(&error));
        zip_source_free(base);
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);
    zip_source_free(base);

    if (zip_source_open(window) < 0) {
        fprintf(stderr, "can't open window source\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_read(window, &c, 1) != 1 || c != '5') {
        fprintf(stderr, "window source returned wrong initial byte\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_seek(window, 0, SEEK_SET) < 0) {
        fprintf(stderr, "can't seek to beginning of window source\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_read(window, &c, 1) != 1 || c != '5') {
        fprintf(stderr, "window source SEEK_SET ignored window start\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_seek(window, 2, SEEK_SET) < 0) {
        fprintf(stderr, "can't seek forward inside window source\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_read(window, &c, 1) != 1 || c != '7') {
        fprintf(stderr, "window source SEEK_SET used wrong offset\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_seek(window, -4, SEEK_CUR) == 0) {
        fprintf(stderr, "window source allowed seek before window start\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_seek(window, -1, SEEK_END) < 0) {
        fprintf(stderr, "can't seek relative to end of window source\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_tell(window) != 4) {
        fprintf(stderr, "window source reported wrong position after SEEK_END\n");
        zip_source_free(window);
        return -1;
    }
    if (zip_source_read(window, &c, 1) != 1 || c != '9') {
        fprintf(stderr, "window source SEEK_END ignored window start\n");
        zip_source_free(window);
        return -1;
    }
    zip_source_free(window);

    return 0;
}


static int
test_large_fragment_source(void) {
    zip_error_t error;
    zip_source_t *source;
    zip_buffer_fragment_t fragments[2];
    zip_uint8_t a = 'a', b = 'b';

    fragments[0].data = &a;
    fragments[0].length = ZIP_INT64_MAX;
    fragments[1].data = &b;
    fragments[1].length = 10;

    zip_error_init(&error);
    if ((source = zip_source_buffer_fragment_create(fragments, 2, 0, &error)) == NULL) {
        fprintf(stderr, "can't create fragment source: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    if (zip_source_open(source) < 0) {
        fprintf(stderr, "can't open fragment source\n");
        zip_source_free(source);
        return -1;
    }
    if (zip_source_seek(source, -10, SEEK_END) < 0) {
        fprintf(stderr, "can't seek to representable offset near end of fragment source\n");
        zip_source_free(source);
        return -1;
    }
    if (zip_source_tell(source) != ZIP_INT64_MAX) {
        fprintf(stderr, "fragment source reported wrong position after SEEK_END\n");
        zip_source_free(source);
        return -1;
    }
    if (zip_source_seek(source, -1, SEEK_END) == 0) {
        fprintf(stderr, "fragment source allowed unrepresentable offset\n");
        zip_source_free(source);
        return -1;
    }
    if (zip_error_code_zip(zip_source_error(source)) != ZIP_ER_INVAL) {
        fprintf(stderr, "fragment source returned wrong error (%d) for unrepresentable offset\n", zip_error_code_zip(zip_source_error(source)));
        zip_source_free(source);
        return -1;
    }
    zip_source_free(source);

    return 0;
}


struct custom_seek_state {
    zip_error_t error;
    int seek_calls;
    zip_int64_t last_offset;
};

static zip_int64_t
custom_seekable_callback(void *userdata, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct custom_seek_state *state = (struct custom_seek_state *)userdata;

    switch (cmd) {
    case ZIP_SOURCE_OPEN:
    case ZIP_SOURCE_CLOSE:
    case ZIP_SOURCE_FREE:
        return 0;

    case ZIP_SOURCE_READ:
        return 0;

    case ZIP_SOURCE_STAT: {
        zip_stat_t *st = (zip_stat_t *)data;
        if (len < sizeof(*st)) {
            zip_error_set(&state->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        zip_stat_init(st);
        return sizeof(*st);
    }

    case ZIP_SOURCE_SEEK: {
        zip_source_args_seek_t *args = ZIP_SOURCE_GET_ARGS(zip_source_args_seek_t, data, len, &state->error);
        if (args == NULL) {
            return -1;
        }
        state->seek_calls++;
        state->last_offset = args->offset;
        if (args->offset < 0) {
            zip_error_set(&state->error, ZIP_ER_INVAL, 0);
            return -1;
        }
        return 0;
    }

    case ZIP_SOURCE_TELL:
        return state->last_offset;

    case ZIP_SOURCE_ERROR:
        return zip_error_to_data(&state->error, data, len);

    case ZIP_SOURCE_SUPPORTS:
        return ZIP_SOURCE_SUPPORTS_SEEKABLE;

    default:
        zip_error_set(&state->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }
}


static int
test_seek_compute_offset_bounds(void) {
    zip_error_t error;
    zip_source_args_seek_t args;
    zip_int64_t ret;

    /* Negative SEEK_END that still lands above ZIP_INT64_MAX must fail with ZIP_ER_INVAL. */
    zip_error_init(&error);
    args.offset = -1;
    args.whence = SEEK_END;
    ret = zip_source_seek_compute_offset(0, (zip_uint64_t)ZIP_INT64_MAX + 10, &args, sizeof(args), &error);
    if (ret != -1 || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "SEEK_END(-1) past ZIP_INT64_MAX failed check (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    /* Negative SEEK_END landing exactly on ZIP_INT64_MAX must succeed. */
    zip_error_init(&error);
    args.offset = -10;
    args.whence = SEEK_END;
    ret = zip_source_seek_compute_offset(0, (zip_uint64_t)ZIP_INT64_MAX + 10, &args, sizeof(args), &error);
    if (ret != ZIP_INT64_MAX || zip_error_code_zip(&error) != ZIP_ER_OK) {
        fprintf(stderr, "SEEK_END(-10) to ZIP_INT64_MAX failed (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    /* Negative SEEK_CUR from offset > length that remains > length must fail with ZIP_ER_INVAL. */
    zip_error_init(&error);
    args.offset = -1;
    args.whence = SEEK_CUR;
    ret = zip_source_seek_compute_offset(20, 10, &args, sizeof(args), &error);
    if (ret != -1 || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "SEEK_CUR(-1) remaining above length failed check (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    /* Negative SEEK_CUR from offset > length landing at length must succeed. */
    zip_error_init(&error);
    args.offset = -10;
    args.whence = SEEK_CUR;
    ret = zip_source_seek_compute_offset(20, 10, &args, sizeof(args), &error);
    if (ret != 10 || zip_error_code_zip(&error) != ZIP_ER_OK) {
        fprintf(stderr, "SEEK_CUR(-10) landing on length failed (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    /* ZIP_INT64_MIN underflow and valid boundary checks. */
    zip_error_init(&error);
    args.offset = ZIP_INT64_MIN;
    args.whence = SEEK_END;
    ret = zip_source_seek_compute_offset(0, (zip_uint64_t)ZIP_INT64_MAX + 6, &args, sizeof(args), &error);
    if (ret != 5 || zip_error_code_zip(&error) != ZIP_ER_OK) {
        fprintf(stderr, "SEEK_END(ZIP_INT64_MIN) valid boundary failed (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    zip_error_init(&error);
    args.offset = ZIP_INT64_MIN;
    args.whence = SEEK_END;
    ret = zip_source_seek_compute_offset(0, (zip_uint64_t)ZIP_INT64_MAX, &args, sizeof(args), &error);
    if (ret != -1 || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "SEEK_END(ZIP_INT64_MIN) underflow failed check (ret=%" PRId64 ", err=%d)\n", ret, zip_error_code_zip(&error));
        zip_error_fini(&error);
        return -1;
    }
    zip_error_fini(&error);

    return 0;
}


static int
test_window_seek_overflow(void) {
    struct custom_seek_state state;
    zip_error_t error;
    zip_source_t *base, *window;
    char buf[1];

    /* Unknown-length window: start + seek_offset > ZIP_INT64_MAX must fail without seeking lower source. */
    zip_error_init(&state.error);
    state.seek_calls = 0;
    state.last_offset = 0;
    zip_error_init(&error);
    if ((base = zip_source_function_create(custom_seekable_callback, &state, &error)) == NULL) {
        fprintf(stderr, "can't create custom source: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    if ((window = zip_source_window_create(base, 5, -1, &error)) == NULL) {
        fprintf(stderr, "can't create window source: %s\n", zip_error_strerror(&error));
        zip_source_free(base);
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_error_fini(&error);
    zip_source_free(base);

    if (zip_source_open(window) < 0) {
        fprintf(stderr, "can't open unknown-length window\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    if (zip_source_seek(window, ZIP_INT64_MAX, SEEK_SET) == 0 || zip_error_code_zip(zip_source_error(window)) != ZIP_ER_INVAL || state.seek_calls != 0) {
        fprintf(stderr, "unknown-length window allowed or forwarded overflowing SEEK_SET\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    if (zip_source_seek(window, ZIP_INT64_MAX - 5, SEEK_SET) < 0 || state.seek_calls != 1 || state.last_offset != ZIP_INT64_MAX) {
        fprintf(stderr, "unknown-length window rejected maximum representable SEEK_SET\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_source_free(window);
    zip_error_fini(&state.error);

    /* Known-length window crossing ZIP_INT64_MAX: seek past ZIP_INT64_MAX must fail with ZIP_ER_INVAL. */
    zip_error_init(&state.error);
    state.seek_calls = 0;
    state.last_offset = 0;
    zip_error_init(&error);
    if ((base = zip_source_function_create(custom_seekable_callback, &state, &error)) == NULL) {
        fprintf(stderr, "can't create custom source: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    if ((window = zip_source_window_create(base, (zip_uint64_t)ZIP_INT64_MAX - 2, 10, &error)) == NULL) {
        fprintf(stderr, "can't create known-length window source: %s\n", zip_error_strerror(&error));
        zip_source_free(base);
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_error_fini(&error);
    zip_source_free(base);

    if (zip_source_open(window) < 0) {
        fprintf(stderr, "can't open known-length window\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    if (zip_source_seek(window, 5, SEEK_SET) == 0 || zip_error_code_zip(zip_source_error(window)) != ZIP_ER_INVAL) {
        fprintf(stderr, "known-length window allowed seek past ZIP_INT64_MAX\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    if (zip_source_seek(window, 2, SEEK_SET) < 0 || zip_source_tell(window) != 2) {
        fprintf(stderr, "known-length window rejected seek at ZIP_INT64_MAX boundary\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_source_free(window);
    zip_error_fini(&state.error);

    /* Seekable window starting past ZIP_INT64_MAX: read must fail with ZIP_ER_SEEK without forwarding negative seek. */
    zip_error_init(&state.error);
    state.seek_calls = 0;
    state.last_offset = 0;
    zip_error_init(&error);
    if ((base = zip_source_function_create(custom_seekable_callback, &state, &error)) == NULL) {
        fprintf(stderr, "can't create custom source: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    if ((window = zip_source_window_create(base, (zip_uint64_t)ZIP_INT64_MAX + 1, 5, &error)) == NULL) {
        fprintf(stderr, "can't create high-start window source: %s\n", zip_error_strerror(&error));
        zip_source_free(base);
        zip_error_fini(&error);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_error_fini(&error);
    zip_source_free(base);

    if (zip_source_open(window) < 0) {
        fprintf(stderr, "can't open high-start window\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    if (zip_source_read(window, buf, 1) >= 0 || zip_error_code_zip(zip_source_error(window)) != ZIP_ER_SEEK || state.seek_calls != 0) {
        fprintf(stderr, "high-start window did not fail with ZIP_ER_SEEK before seeking lower source\n");
        zip_source_free(window);
        zip_error_fini(&state.error);
        return -1;
    }
    zip_source_free(window);
    zip_error_fini(&state.error);

    return 0;
}


int
main(int argc, char *argv[]) {
    if (argc > 2) {
        fprintf(stderr, "usage: %s [ignored]\n", argv[0]);
        return 1;
    }

    if (test_unknown_length_window() < 0) {
        return 1;
    }
    if (test_large_fragment_source() < 0) {
        return 1;
    }
    if (test_seek_compute_offset_bounds() < 0) {
        return 1;
    }
    if (test_window_seek_overflow() < 0) {
        return 1;
    }

    return 0;
}
