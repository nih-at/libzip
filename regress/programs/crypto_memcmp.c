/*
 crypto_memcmp.c -- verify constant-time crypto buffer comparison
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

#include "cmocka_utilities.h"

#include "zipint.h"

#define TEST_DATA_SIZE 10

struct test_data {
    size_t length;
    zip_uint8_t lhs[TEST_DATA_SIZE];
    zip_uint8_t rhs[TEST_DATA_SIZE];
    int expected;
    const char *name;
};

typedef struct test_data test_data_t;

/* clang-format off */
const test_data_t test_data[] = {
    {.length = 0, .lhs = {0x01}, .rhs = {0xff}, .expected = 0, .name = "zero-length"},
    {.length = TEST_DATA_SIZE, .lhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .rhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .expected = 0, .name = "equal"},
    {.length = TEST_DATA_SIZE, .lhs = {0x11, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .rhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .expected = 1, .name = "diff-first"},
    {.length = TEST_DATA_SIZE, .lhs = {0x10, 0x20, 0x30, 0x40, 0x51, 0x60, 0x70, 0x80, 0x90, 0xa0}, .rhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .expected = 1, .name = "diff-middle"},
    {.length = TEST_DATA_SIZE, .lhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa1}, .rhs = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}, .expected = 1, .name = "diff-last"},
    {.length = 4, .lhs = {0x10, 0x20, 0x30, 0x40, 0xff}, .rhs = {0x10, 0x20, 0x30, 0x40, 0x00}, .expected = 0, .name = "prefix-equal"}
};
/* clang-format on */

size_t test_data_count = sizeof(test_data) / sizeof(test_data[0]);

const char *test_name(void *state) {
    test_data_t *test = (test_data_t *)state;
    return test->name;
}

void run_test(void **state) {
    test_data_t *test = (test_data_t *)*state;

    assert_int_equal(_zip_crypto_memcmp(test->lhs, test->rhs, test->length), test->expected);
}

int main(void) {
    return run_test_table("crypto_memcmp", run_test, test_name, (void *)test_data, sizeof(test_data[0]), test_data_count);
}
