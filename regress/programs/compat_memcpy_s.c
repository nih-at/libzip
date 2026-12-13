/*
  compat_memcpy_s.c -- unit tests for the memcpy_s fallback shim contract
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

#include <setjmp.h>
#include <string.h>

#include "cmocka_utilities.h"

#include "compat.h"

static void test_overflow_fails_and_zeroes(void **state) {
    unsigned char dst[8];

    (void)state;

    memset(dst, 0xaa, sizeof(dst));
    assert_int_not_equal(memcpy_s(dst, sizeof(dst), "1234567890", 10), 0);
    for (size_t i = 0; i < sizeof(dst); i++) {
	assert_int_equal(dst[i], 0x00);
    }
}

static void test_exact_and_short_copies_succeed(void **state) {
    unsigned char dst[8];

    (void)state;

    memset(dst, 0xaa, sizeof(dst));
    assert_int_equal(memcpy_s(dst, sizeof(dst), "12345678", 8), 0);
    assert_memory_equal(dst, "12345678", 8);

    memset(dst, 0xaa, sizeof(dst));
    assert_int_equal(memcpy_s(dst, sizeof(dst), "xy", 2), 0);
    assert_memory_equal(dst, "xy", 2);
    assert_int_equal(dst[2], 0xaa); /* beyond count untouched */
}

static void test_null_arguments_fail(void **state) {
    unsigned char dst[8];

    (void)state;

    assert_int_not_equal(memcpy_s(NULL, sizeof(dst), "x", 1), 0);

    memset(dst, 0xaa, sizeof(dst));
    assert_int_not_equal(memcpy_s(dst, sizeof(dst), NULL, 4), 0);
    for (size_t i = 0; i < sizeof(dst); i++) {
	assert_int_equal(dst[i], 0x00);
    }
}

int main(void) {
    const struct CMUnitTest tests[] = {
	cmocka_unit_test(test_overflow_fails_and_zeroes),
	cmocka_unit_test(test_exact_and_short_copies_succeed),
	cmocka_unit_test(test_null_arguments_fail),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
