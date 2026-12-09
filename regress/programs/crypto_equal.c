/*
  crypto_equal.c -- verify internal constant-time comparison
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

#include "cmocka_utilities.h"

#include "zipint.h"

#define TEST_DATA_SIZE 10

struct test_data {
    size_t length;
    zip_uint8_t a[TEST_DATA_SIZE];
    zip_uint8_t b[TEST_DATA_SIZE];
    bool expected;
    const char *name;
};

typedef struct test_data test_data_t;

/* clang-format off */
const test_data_t test_data[] = {
    {.length = 0, .a = {0x00}, .b = {0xff}, .expected = true, .name = "zero_length"},
    {.length = 10, .a = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .b = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .expected = true, .name = "equal"},
    {.length = 10, .a = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .b = {0x00, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .expected = false, .name = "diff_first_byte"},
    {.length = 10, .a = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .b = {0x01, 0x23, 0x45, 0x67, 0x88, 0xab, 0xcd, 0xef, 0x10, 0x20}, .expected = false, .name = "diff_middle_byte"},
    {.length = 10, .a = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x20}, .b = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x10, 0x21}, .expected = false, .name = "diff_last_byte"},
    {.length = 2, .a = {0xaa, 0x55, 0x01}, .b = {0xaa, 0x55, 0x02}, .expected = true, .name = "prefix_equal"},
};
/* clang-format on */

size_t test_data_count = sizeof(test_data) / sizeof(test_data[0]);

static const char *test_name(void *state) {
    const test_data_t *test = (const test_data_t *)state;
    return test->name;
}

static void run_test(void **state) {
    const test_data_t *test = (const test_data_t *)*state;

    assert_int_equal(_zip_crypto_equal(test->a, test->b, test->length), test->expected);
}

int main(void) {
    return run_test_table("crypto_equal", run_test, test_name, (void *)test_data, sizeof(test_data[0]), test_data_count);
}
