/*
  source_buffer.c -- unit tests for the in-memory buffer source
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
#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"
#include "zip.h"

#define ZIP_MIN(a, b) ((a) < (b) ? (a) : (b))
#define ZIP_MAX(a, b) ((a) > (b) ? (a) : (b))

/* The buffer source allocates write fragments of this size (WRITE_FRAGMENT_SIZE in zip_source_buffer.c). */
#define WRITE_FRAGMENT 65536

#define MODEL_MAX (4 * WRITE_FRAGMENT)

typedef struct {
    zip_uint8_t data[MODEL_MAX];
    zip_uint64_t size;
} model_t;

static void reset_error(zip_error_t *error) {
    zip_error_fini(error);
    zip_error_init(error);
}

static zip_uint32_t rng_state;

static zip_uint32_t rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static void fill_pattern(zip_uint8_t *data, zip_uint64_t length, zip_uint8_t seed) {
    zip_uint64_t i;

    for (i = 0; i < length; i++) {
        data[i] = (zip_uint8_t)(seed + i * 7);
    }
}

static zip_source_t *create_fragmented(const zip_uint8_t *data, const zip_uint64_t *lengths, zip_uint64_t nfragments) {
    zip_buffer_fragment_t fragments[16];
    zip_uint64_t i, offset = 0;
    zip_error_t error;
    zip_source_t *source;

    assert_true(nfragments <= 16);
    for (i = 0; i < nfragments; i++) {
        fragments[i].data = (zip_uint8_t *)data + offset;
        fragments[i].length = lengths[i];
        offset += lengths[i];
    }

    zip_error_init(&error);
    source = zip_source_buffer_fragment_create(fragments, nfragments, 0, &error);
    assert_non_null(source);
    zip_error_fini(&error);
    return source;
}

static void seek_to(zip_source_t *source, zip_uint64_t offset) {
    assert_int_equal(zip_source_seek(source, (zip_int64_t)offset, SEEK_SET), 0);
    assert_int_equal(zip_source_tell(source), (zip_int64_t)offset);
}

static void check_contents(zip_source_t *source, const zip_uint8_t *expected, zip_uint64_t size) {
    zip_uint8_t *got = malloc(size + 1);
    zip_int64_t n;

    assert_non_null(got);
    assert_int_equal(zip_source_open(source), 0);
    n = zip_source_read(source, got, size + 1);
    assert_int_equal(n, (zip_int64_t)size);
    assert_memory_equal(got, expected, size);
    assert_int_equal(zip_source_read(source, got, 1), 0);
    assert_int_equal(zip_source_close(source), 0);
    free(got);
}

/* Read every range [start, start + length) of a source made of fragments of different sizes, including zero length fragments, and compare with the flat data. */
static void test_read_all_ranges(void **state) {
    zip_uint8_t data[64];
    const zip_uint64_t lengths[] = {1, 0, 7, 16, 0, 3, 37};
    zip_uint8_t got[64];
    zip_source_t *source;
    zip_uint64_t start, length;
    zip_int64_t n;

    (void)state;
    fill_pattern(data, sizeof(data), 1);
    source = create_fragmented(data, lengths, sizeof(lengths) / sizeof(lengths[0]));
    assert_int_equal(zip_source_open(source), 0);

    for (start = 0; start <= sizeof(data); start++) {
        for (length = 0; length <= sizeof(data) - start + 1; length++) {
            seek_to(source, start);
            n = zip_source_read(source, got, length);
            assert_int_equal(n, (zip_int64_t)ZIP_MIN(length, sizeof(data) - start));
            assert_memory_equal(got, data + start, (size_t)n);
            assert_int_equal(zip_source_tell(source), (zip_int64_t)(start + (zip_uint64_t)n));
        }
    }

    /* Reading in small steps crosses every fragment boundary. */
    seek_to(source, 0);
    for (start = 0; start < sizeof(data); start += 3) {
        n = zip_source_read(source, got, 3);
        assert_int_equal(n, (zip_int64_t)ZIP_MIN(3, sizeof(data) - start));
        assert_memory_equal(got, data + start, (size_t)n);
    }
    assert_int_equal(zip_source_read(source, got, sizeof(got)), 0);

    assert_int_equal(zip_source_close(source), 0);
    zip_source_free(source);
}

static void test_create_arguments(void **state) {
    zip_buffer_fragment_t fragments[2];
    zip_uint8_t byte = 'x';
    zip_error_t error;
    zip_source_t *source;
    zip_uint8_t got[2];

    (void)state;
    zip_error_init(&error);

    /* NULL data is fine for an empty buffer, but not with a length. */
    assert_null(zip_source_buffer_create(NULL, 1, 0, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);
    reset_error(&error);

    source = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(source);
    assert_int_equal(zip_source_open(source), 0);
    assert_int_equal(zip_source_read(source, got, sizeof(got)), 0);
    assert_int_equal(zip_source_close(source), 0);
    zip_source_free(source);

    /* A zero length fragment may have NULL data, a non-empty one may not. */
    fragments[0].data = NULL;
    fragments[0].length = 0;
    fragments[1].data = &byte;
    fragments[1].length = 1;
    source = zip_source_buffer_fragment_create(fragments, 2, 0, &error);
    assert_non_null(source);
    check_contents(source, &byte, 1);
    zip_source_free(source);

    fragments[1].data = NULL;
    assert_null(zip_source_buffer_fragment_create(fragments, 2, 0, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);
    reset_error(&error);

    assert_null(zip_source_buffer_fragment_create(NULL, 1, 0, &error));
    assert_int_equal(zip_error_code_zip(&error), ZIP_ER_INVAL);

    zip_error_fini(&error);
}

/* Writes that span several write fragments, then partial overwrites at and around fragment boundaries. */
static void test_write_across_fragments(void **state) {
    static zip_uint8_t expected[2 * WRITE_FRAGMENT + 100];
    static zip_uint8_t patch[WRITE_FRAGMENT + 10];
    const zip_uint64_t size = sizeof(expected);
    const zip_uint64_t patch_offsets[] = {0, WRITE_FRAGMENT - 5, WRITE_FRAGMENT, WRITE_FRAGMENT + 1, 2 * WRITE_FRAGMENT - 1};
    zip_error_t error;
    zip_source_t *source;
    zip_uint64_t i;

    (void)state;
    zip_error_init(&error);
    source = zip_source_buffer_create(NULL, 0, 0, &error);
    assert_non_null(source);

    fill_pattern(expected, size, 3);
    assert_int_equal(zip_source_begin_write(source), 0);
    assert_int_equal(zip_source_write(source, expected, size), (zip_int64_t)size);
    assert_int_equal(zip_source_tell_write(source), (zip_int64_t)size);

    fill_pattern(patch, sizeof(patch), 99);
    for (i = 0; i < sizeof(patch_offsets) / sizeof(patch_offsets[0]); i++) {
        zip_uint64_t length = ZIP_MIN(sizeof(patch), size - patch_offsets[i]);
        assert_int_equal(zip_source_seek_write(source, (zip_int64_t)patch_offsets[i], SEEK_SET), 0);
        assert_int_equal(zip_source_write(source, patch, length), (zip_int64_t)length);
        memcpy(expected + patch_offsets[i], patch, (size_t)length);
    }

    /* Appending at the exact end of the last fragment. */
    assert_int_equal(zip_source_seek_write(source, 0, SEEK_END), 0);
    assert_int_equal(zip_source_write(source, patch, 0), 0);
    assert_int_equal(zip_source_commit_write(source), 0);

    check_contents(source, expected, size);
    zip_source_free(source);
    zip_error_fini(&error);
}

/* Cloning shares fragments with the original. Writing to a shared fragment must not change the original, either before commit or after rollback. */
static void test_clone_copy_on_write(void **state) {
    zip_uint8_t data[40], expected[64], patch[10];
    const zip_uint64_t lengths[] = {10, 10, 10, 10};
    const zip_uint64_t clone_offsets[] = {1, 9, 10, 11, 20, 25, 40};
    zip_uint64_t i, j;

    (void)state;
    fill_pattern(patch, sizeof(patch), 200);

    for (i = 0; i < sizeof(clone_offsets) / sizeof(clone_offsets[0]); i++) {
        zip_uint64_t offset = clone_offsets[i];

        for (j = 0; j < offset; j += 3) {
            zip_uint64_t length = ZIP_MIN(sizeof(patch), offset - j);
            zip_source_t *source;

            fill_pattern(data, sizeof(data), 5);
            source = create_fragmented(data, lengths, 4);

            /* Cloning is refused when more of the last shared fragment would be wasted than kept. */
            if (zip_source_begin_write_cloning(source, offset) < 0) {
                assert_int_equal(zip_error_code_zip(zip_source_error(source)), ZIP_ER_OPNOTSUPP);
                assert_true((10 - (offset - 1) % 10 - 1) > offset);
                zip_source_free(source);
                continue;
            }

            /* rollback */
            assert_int_equal(zip_source_tell_write(source), (zip_int64_t)offset);
            assert_int_equal(zip_source_seek_write(source, (zip_int64_t)j, SEEK_SET), 0);
            assert_int_equal(zip_source_write(source, patch, length), (zip_int64_t)length);
            zip_source_rollback_write(source);
            fill_pattern(expected, sizeof(data), 5);
            assert_memory_equal(data, expected, sizeof(data));
            check_contents(source, expected, sizeof(data));

            /* commit */
            assert_int_equal(zip_source_begin_write_cloning(source, offset), 0);
            assert_int_equal(zip_source_seek_write(source, (zip_int64_t)j, SEEK_SET), 0);
            assert_int_equal(zip_source_write(source, patch, length), (zip_int64_t)length);
            assert_int_equal(zip_source_write(source, patch, 3), 3);
            /* the caller's data is never written to */
            assert_memory_equal(data, expected, sizeof(data));
            assert_int_equal(zip_source_commit_write(source), 0);

            memcpy(expected + j, patch, (size_t)length);
            memcpy(expected + j + length, patch, 3);
            check_contents(source, expected, ZIP_MAX(offset, j + length + 3));
            zip_source_free(source);
        }
    }
}

/* Random sequences of reads, seeks, writes, clones, commits and rollbacks, checked against a flat copy of the data. */
static void test_random_operations(void **state) {
    static model_t in, out;
    static zip_uint8_t scratch[MODEL_MAX];
    zip_uint8_t base[300];
    zip_uint64_t lengths[8];
    zip_uint64_t round, step, i, offset, in_offset = 0, out_offset = 0;
    bool writing;
    zip_source_t *source;

    (void)state;
    rng_state = 0x1234567;

    for (round = 0; round < 200; round++) {
        zip_uint64_t nfragments = 1 + rng() % 8, total = 0;

        for (i = 0; i < nfragments; i++) {
            lengths[i] = rng() % (sizeof(base) / 8 + 1);
            total += lengths[i];
        }
        fill_pattern(base, total, (zip_uint8_t)round);
        source = create_fragmented(base, lengths, nfragments);
        memcpy(in.data, base, (size_t)total);
        in.size = total;
        assert_int_equal(zip_source_open(source), 0);
        in_offset = 0;
        writing = false;

        for (step = 0; step < 60; step++) {
            switch (rng() % 8) {
            case 0: /* read */ {
                zip_uint64_t length = rng() % 200;
                zip_int64_t n = zip_source_read(source, scratch, length);
                zip_uint64_t expected_n = ZIP_MIN(length, in.size - in_offset);
                assert_int_equal(n, (zip_int64_t)expected_n);
                assert_memory_equal(scratch, in.data + in_offset, (size_t)expected_n);
                in_offset += expected_n;
                break;
            }
            case 1: /* seek */
                offset = rng() % (in.size + 1);
                seek_to(source, offset);
                in_offset = offset;
                break;

            case 2: /* begin write, possibly cloning */
                if (writing) {
                    break;
                }
                offset = (rng() % 2) ? 0 : rng() % (in.size + 1);
                if (offset == 0 ? zip_source_begin_write(source) == 0 : zip_source_begin_write_cloning(source, offset) == 0) {
                    memcpy(out.data, in.data, (size_t)offset);
                    out.size = offset;
                    out_offset = offset;
                    writing = true;
                }
                else {
                    /* cloning is not supported when too much of the last fragment would be wasted */
                    assert_int_equal(zip_error_code_zip(zip_source_error(source)), ZIP_ER_OPNOTSUPP);
                    reset_error(zip_source_error(source));
                }
                break;

            case 3: /* write */
            case 4:
                if (writing) {
                    zip_uint64_t length = rng() % (rng() % 4 == 0 ? 3 * WRITE_FRAGMENT / 2 : 100);
                    if (out_offset + length > MODEL_MAX) {
                        break;
                    }
                    fill_pattern(scratch, length, (zip_uint8_t)rng());
                    assert_int_equal(zip_source_write(source, scratch, length), (zip_int64_t)length);
                    memcpy(out.data + out_offset, scratch, (size_t)length);
                    out_offset += length;
                    out.size = ZIP_MAX(out.size, out_offset);
                }
                break;

            case 5: /* seek write */
                if (writing) {
                    offset = rng() % (out.size + 1);
                    assert_int_equal(zip_source_seek_write(source, (zip_int64_t)offset, SEEK_SET), 0);
                    assert_int_equal(zip_source_tell_write(source), (zip_int64_t)offset);
                    out_offset = offset;
                }
                break;

            case 6: /* commit */
                if (writing) {
                    assert_int_equal(zip_source_commit_write(source), 0);
                    in = out;
                    writing = false;
                    /* committing closes the source for reading */
                    assert_int_equal(zip_source_open(source), 0);
                    in_offset = 0;
                }
                break;

            case 7: /* rollback */
                if (writing) {
                    zip_source_rollback_write(source);
                    writing = false;
                }
                break;
            }
        }

        if (writing) {
            /* committing closes the source for reading */
            assert_int_equal(zip_source_commit_write(source), 0);
            in = out;
        }
        else {
            assert_int_equal(zip_source_close(source), 0);
        }
        check_contents(source, in.data, in.size);
        zip_source_free(source);
    }
}

int main(void) {
    /* clang-format off */
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_read_all_ranges),
        cmocka_unit_test(test_create_arguments),
        cmocka_unit_test(test_write_across_fragments),
        cmocka_unit_test(test_clone_copy_on_write),
        cmocka_unit_test(test_random_operations),
    };
    /* clang-format on */

    return cmocka_run_group_tests(tests, NULL, NULL);
}
