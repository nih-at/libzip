/*
  hash_table.c -- unit tests for internal hash table arithmetic and resizing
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

#include "zipint.h"


static int check_null_and_empty(void) {
    zip_error_t error;
    zip_hash_t *hash;
    int fail = 0;

    zip_error_init(&error);

    _zip_hash_free(NULL);
    _zip_hash_revert(NULL);

    if (_zip_hash_reserve_capacity(NULL, 1, &error) || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "_zip_hash_reserve_capacity(NULL) did not fail with ZIP_ER_INVAL\n");
        fail = 1;
    }

    zip_error_init(&error);
    hash = _zip_hash_new(&error);
    if (hash == NULL) {
        fprintf(stderr, "_zip_hash_new failed: %s\n", zip_error_strerror(&error));
        zip_error_fini(&error);
        return 1;
    }

    _zip_hash_revert(hash);

    if (_zip_hash_lookup(hash, (const zip_uint8_t *)"missing", 0, &error) != -1 || zip_error_code_zip(&error) != ZIP_ER_NOENT) {
        fprintf(stderr, "empty lookup did not return ZIP_ER_NOENT\n");
        fail = 1;
    }
    zip_error_init(&error);
    if (_zip_hash_delete(hash, (const zip_uint8_t *)"missing", &error) || zip_error_code_zip(&error) != ZIP_ER_NOENT) {
        fprintf(stderr, "empty delete did not return ZIP_ER_NOENT\n");
        fail = 1;
    }
    zip_error_init(&error);
    if (!_zip_hash_reserve_capacity(hash, 0, &error)) {
        fprintf(stderr, "zero-capacity reserve failed: %s\n", zip_error_strerror(&error));
        fail = 1;
    }
    zip_error_init(&error);
    if (_zip_hash_add(hash, NULL, 0, 0, &error) || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "NULL name add did not return ZIP_ER_INVAL\n");
        fail = 1;
    }
    zip_error_init(&error);
    if (_zip_hash_add(hash, (const zip_uint8_t *)"bad-idx", (zip_uint64_t)ZIP_INT64_MAX + 1, 0, &error) || zip_error_code_zip(&error) != ZIP_ER_INVAL) {
        fprintf(stderr, "out-of-range index add did not return ZIP_ER_INVAL\n");
        fail = 1;
    }

    _zip_hash_free(hash);
    zip_error_fini(&error);
    return fail;
}


static int check_reserve_small_and_boundaries(void) {
    static const zip_uint64_t capacities[] = {0, 1, 10, 192, 193, 384, 385};
    zip_error_t error;
    size_t i;
    int fail = 0;

    zip_error_init(&error);

    for (i = 0; i < sizeof(capacities) / sizeof(capacities[0]); i++) {
        zip_hash_t *hash = _zip_hash_new(&error);
        zip_int64_t found;

        if (hash == NULL) {
            fprintf(stderr, "_zip_hash_new failed at capacity index %zu\n", i);
            zip_error_fini(&error);
            return 1;
        }
        if (!_zip_hash_reserve_capacity(hash, capacities[i], &error)) {
            fprintf(stderr, "_zip_hash_reserve_capacity(%llu) failed: %s\n", (unsigned long long)capacities[i], zip_error_strerror(&error));
            _zip_hash_free(hash);
            fail = 1;
            continue;
        }
        if (!_zip_hash_add(hash, (const zip_uint8_t *)"alpha", 42, 0, &error)) {
            fprintf(stderr, "_zip_hash_add after reserve(%llu) failed: %s\n", (unsigned long long)capacities[i], zip_error_strerror(&error));
            _zip_hash_free(hash);
            fail = 1;
            continue;
        }
        found = _zip_hash_lookup(hash, (const zip_uint8_t *)"alpha", 0, &error);
        if (found != 42) {
            fprintf(stderr, "lookup after reserve(%llu) returned %lld instead of 42\n", (unsigned long long)capacities[i], (long long)found);
            fail = 1;
        }
        _zip_hash_free(hash);
    }

    zip_error_fini(&error);
    return fail;
}


static int check_growth_shrink_and_revert(void) {
    enum { TOTAL_ENTRIES = 500, KEEP_ENTRIES = 4 };
    char names[TOTAL_ENTRIES][32];
    zip_error_t error;
    zip_hash_t *hash;
    int i;
    int fail = 0;

    zip_error_init(&error);
    for (i = 0; i < TOTAL_ENTRIES; i++) {
        snprintf(names[i], sizeof(names[i]), "entry-%04d", i);
    }

    /* Grow across 256 -> 512 -> 1024 and shrink back below 1% fill. */
    hash = _zip_hash_new(&error);
    if (hash == NULL) {
        fprintf(stderr, "_zip_hash_new failed\n");
        zip_error_fini(&error);
        return 1;
    }

    for (i = 0; i < TOTAL_ENTRIES; i++) {
        if (!_zip_hash_add(hash, (const zip_uint8_t *)names[i], (zip_uint64_t)i, 0, &error)) {
            fprintf(stderr, "insert %d failed: %s\n", i, zip_error_strerror(&error));
            fail = 1;
            break;
        }
    }

    if (_zip_hash_add(hash, (const zip_uint8_t *)names[0], 999, 0, &error) || zip_error_code_zip(&error) != ZIP_ER_EXISTS) {
        fprintf(stderr, "duplicate insert did not return ZIP_ER_EXISTS\n");
        fail = 1;
    }
    zip_error_init(&error);

    for (i = 0; i < TOTAL_ENTRIES; i++) {
        if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[i], 0, &error) != i) {
            fprintf(stderr, "lookup %d failed\n", i);
            fail = 1;
            break;
        }
    }

    for (i = KEEP_ENTRIES; i < TOTAL_ENTRIES; i++) {
        if (!_zip_hash_delete(hash, (const zip_uint8_t *)names[i], &error)) {
            fprintf(stderr, "delete %d failed: %s\n", i, zip_error_strerror(&error));
            fail = 1;
            break;
        }
    }

    for (i = 0; i < KEEP_ENTRIES; i++) {
        if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[i], 0, &error) != i) {
            fprintf(stderr, "kept entry %d missing after shrink\n", i);
            fail = 1;
        }
    }
    for (i = KEEP_ENTRIES; i < TOTAL_ENTRIES; i++) {
        zip_error_init(&error);
        if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[i], 0, &error) != -1 || zip_error_code_zip(&error) != ZIP_ER_NOENT) {
            fprintf(stderr, "deleted entry %d still present\n", i);
            fail = 1;
            break;
        }
    }
    _zip_hash_free(hash);

    /* Mix ZIP_FL_UNCHANGED entries with transient ones, delete+re-add, then revert. */
    zip_error_init(&error);
    hash = _zip_hash_new(&error);
    if (hash == NULL) {
        zip_error_fini(&error);
        return 1;
    }

    for (i = 0; i < KEEP_ENTRIES; i++) {
        if (!_zip_hash_add(hash, (const zip_uint8_t *)names[i], (zip_uint64_t)i, ZIP_FL_UNCHANGED, &error)) {
            fprintf(stderr, "unchanged insert %d failed\n", i);
            fail = 1;
        }
    }
    for (i = KEEP_ENTRIES; i < TOTAL_ENTRIES; i++) {
        if (!_zip_hash_add(hash, (const zip_uint8_t *)names[i], (zip_uint64_t)i, 0, &error)) {
            fprintf(stderr, "transient insert %d failed\n", i);
            fail = 1;
            break;
        }
    }

    if (!_zip_hash_delete(hash, (const zip_uint8_t *)names[0], &error)) {
        fprintf(stderr, "delete unchanged entry failed\n");
        fail = 1;
    }
    if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[0], ZIP_FL_UNCHANGED, &error) != 0) {
        fprintf(stderr, "unchanged lookup after delete failed\n");
        fail = 1;
    }
    zip_error_init(&error);
    if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[0], 0, &error) != -1 || zip_error_code_zip(&error) != ZIP_ER_NOENT) {
        fprintf(stderr, "current lookup after delete succeeded unexpectedly\n");
        fail = 1;
    }
    zip_error_init(&error);
    if (!_zip_hash_add(hash, (const zip_uint8_t *)names[0], 777, 0, &error) || _zip_hash_lookup(hash, (const zip_uint8_t *)names[0], 0, &error) != 777) {
        fprintf(stderr, "re-add deleted unchanged entry failed\n");
        fail = 1;
    }

    _zip_hash_revert(hash);

    for (i = 0; i < KEEP_ENTRIES; i++) {
        if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[i], 0, &error) != i) {
            fprintf(stderr, "reverted unchanged entry %d not restored\n", i);
            fail = 1;
        }
    }
    for (i = KEEP_ENTRIES; i < TOTAL_ENTRIES; i++) {
        zip_error_init(&error);
        if (_zip_hash_lookup(hash, (const zip_uint8_t *)names[i], 0, &error) != -1 || zip_error_code_zip(&error) != ZIP_ER_NOENT) {
            fprintf(stderr, "transient entry %d survived revert\n", i);
            fail = 1;
            break;
        }
    }

    _zip_hash_free(hash);
    zip_error_fini(&error);
    return fail;
}


int main(void) {
    int fail = 0;

    fail += check_null_and_empty();
    fail += check_reserve_small_and_boundaries();
    fail += check_growth_shrink_and_revert();

    return fail ? 1 : 0;
}
