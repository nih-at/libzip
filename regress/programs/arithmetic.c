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

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../../lib/common.h"
#include "cmocka_utilities.h"

struct test_data {
    uint64_t a;
    uint64_t b;
    bool fits;
    const char *name;
};
typedef struct test_data test_data_t;

struct test_data_signed {
    uint64_t a;
    int64_t b;
    bool fits;
    const char *name;
};
typedef struct test_data_signed test_data_signed_t;

struct test_data_3 {
    uint64_t a;
    uint64_t b;
    uint64_t c;
    bool fits;
    const char *name;
};
typedef struct test_data_3 test_data_3_t;

struct test_data_3_signed {
    uint64_t a;
    int64_t b;
    uint64_t c;
    bool fits;
    const char *name;
};
typedef struct test_data_3_signed test_data_3_signed_t;

/* clang-format off */
test_data_t test_unsigned_add_fits[] = {
    { 0, 0, true, "zero"},
    {1, 2, true, "small"},
    { UINT64_MAX, 0, true, "max_0"},
    {UINT64_MAX, 1, false, "max_1"},
    {UINT64_MAX - 1, 1, true, "almost_max_1"},
    {0, UINT64_MAX, true, "0_max"},
    {1, UINT64_MAX, false, "1_max"},
    {1, UINT64_MAX - 1, true, "1_almost_max"},
    {UINT64_MAX, UINT64_MAX, false, "max_max"},
    {UINT64_MAX / 2, UINT64_MAX / 2 + 1, true, "half_max_plus_one"},
    {UINT64_MAX / 2 + 1, UINT64_MAX / 2 + 1, false, "half_max_plus_one_twice"}
};

test_data_3_t test_unsigned_add_three_fits[] = {
    { 1, 2, 3, true, "1_2_3"},
    { 0, 0, 0, true, "0_0_0"},
    { UINT64_MAX / 3, UINT64_MAX / 3, UINT64_MAX / 3, true, "third_max"},
    { UINT64_MAX, 1, 0, false, "max_1_0"},
    { UINT64_MAX - 1, 2, 0, false, "almost_max_2_0"},
    { UINT64_MAX / 2, UINT64_MAX / 2, 1, true, "half_max_half_max_1"},
    { UINT64_MAX / 2, UINT64_MAX / 2, 2, false, "half_max_half_max_2"},
    { UINT64_MAX - 10, 5, 10, false, "almost_max_5_10"},
    { UINT64_MAX - 2, 1, 1, true, "almost_max_2_1_1"},
    { UINT64_MAX - 1, 1, 1, false, "almost_max_1_1"},
    {1, 1, UINT64_MAX - 1, false, "1_1_almost_max"}
};

test_data_3_t test_unsigned_add_fits_capped[] = {
    { 1, 2, 3, true, "1_2_3"},
    { 1, 2, 2, false, "1_2_2"},
    {1, 2, 4, true, "1_2_4"},
    { 1, 2, 4, true, "1_2_4"},
    {1, 10, 5, false, "1_10_5"},
    {10, 1, 5, false, "10_1_5"},
    { 0, 0, 0, true, "0_0_0"},
    { 5, 5, 5, false, "5_5_5"},
    { 10, 1, 9, false, "10_1_9"},
    {1, 10, 9, false, "1_10_9"},
    { UINT64_MAX, 1, UINT64_MAX, false, "max_1_max"}
};

test_data_t test_unsigned_subtract_fits[] = {
    { 10, 5, true, "10_5"},
    { 100, 100, true, "100_100"},
    {100, 101, false, "100_101"},
    { 0, 0, true, "0_0"},
    { 0, UINT64_MAX, false, "0_max"},
    {1, 0, true, "1_0"},
    {1, UINT64_MAX, false, "1_max"},
    { UINT64_MAX, 1, true, "max_1"},
    { UINT64_MAX, UINT64_MAX, true, "max_max"},
};

test_data_3_t test_unsigned_multiply_fits_capped[] = {
    {0, 0, 10, true, "0_0_10"},
    {0, 1, 10, true, "0_1_10"},
    {1, 0, 10, true, "1_0_10"},
    {UINT64_MAX, 1, UINT64_MAX, true, "max_1"},
    {1, UINT64_MAX, UINT64_MAX, true, "1_max"},
    { 2, 3, 10, true, "2_3_10"},
    { 6, 2, 10, false, "6_2_10"},
    { 5, 2, 10, true, "5_2_10"},
    { 5, 3, 10, false, "5_3_10"},
    {4294967295, 4294967295, UINT64_MAX, true, "sqrt_sqrt"},
    { UINT64_MAX / 2, 2, UINT64_MAX, true, "half_max_2_max"},
    { UINT64_MAX / 2 + 1, 2, UINT64_MAX, false, "half_max_plus_one_2_max"},
    { UINT64_MAX, 2, UINT64_MAX, false, "max_2_max"},
    {UINT64_MAX, UINT64_MAX, UINT64_MAX, false, "max_max_max"},
};

test_data_signed_t test_unsigned_plus_signed_fits[] = {
    {0, 0, true, "0_0"},
    {0, -5, false, "0_minus_5"},
    {0, INT64_MIN, false, "0_min"},
    {(uint64_t)INT64_MAX + 1, INT64_MIN, true, "min_min"},
    {UINT64_MAX, INT64_MIN, true, "max_min"},
    {UINT64_MAX, INT64_MAX, false, "max_max"},
    { 1, 2, true, "1_2"},
    { 100, 50, true, "100_50"},
    { UINT64_MAX, 1, false, "max_1"},
    { 10, -5, true, "10_minus_5"},
    { UINT64_MAX, -1, true, "max_minus_1"},
    { 5, -3, true, "5_minus_3"},
    { 5, -10, false, "5_minus_10"},
    { 0, -1, false, "0_minus_1"},
    {1, -1, true, "1_minus_1"},
    {UINT64_MAX, -1, true, "max_minus_1"},
    { UINT64_MAX, 0, true, "max_0"},
    { 100, 0, true, "100_0"},
    {0, -1, false, "0_minus_1"},
    {1, -2, false, "1_minus_2"},
    {1, -1, true, "1_minus_1"},
};

test_data_3_signed_t test_unsigned_plus_signed_fits_capped[] = {
    {0, 0, 10, true, "0_0_10"},
    {0, 1, 10, true, "0_1_10"},
    {1, 0, 10, true, "1_0_10"},
    { 2, 3, 10, true, "2_3_10"},
    { 6, 6, 10, false, "6_6_10"},
    { 2, -2, 10, true, "2_minus_2"},
    { 2, -3, 10, false, "2_minus_3"},
    { 20, -5, 10, false, "20_minus_5_10"},
    {UINT64_MAX, INT64_MIN, INT64_MAX, true, "max_min"},
    {10, 0, 10, true, "10_0_10"},
    {15, -6, 10, true, "15_minus_6_10"},
    {15, -5, 10, true, "15_minus_5_10"},
    {15, -4, 10, false, "15_minus_4_10"},
    {0, -1, UINT64_MAX, false, "0_minus_1_max"},
    {2, -3, UINT64_MAX, false, "2_minus_3_max"},
    {0, INT64_MIN, UINT64_MAX, false, "0_min_max"},
};

/* clang-format on */


const char *test_data_name(void *state) {
    test_data_t *test = (test_data_t *)state;

    return test->name;
}

const char *test_data_3_name(void *state) {
    test_data_3_t *test = (test_data_3_t *)state;
    return test->name;
}

const char *test_data_signed_name(void *state) {
    test_data_signed_t *test = (test_data_signed_t *)state;
    return test->name;
}

const char *test_data_3_signed_name(void *state) {
    test_data_3_signed_t *test = (test_data_3_signed_t *)state;
    return test->name;
}

void run_test_unsigned_add_fits(void **state) {
    test_data_t *test = (test_data_t *)*state;
    bool fits = UNSIGNED_ADD_FITS(test->a, test->b);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_add_fits(void **state) {
    test_data_t *test = (test_data_t *)*state;
    uint64_t sum = test->a + test->b;
    uint64_t r = sum ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_ADD_FITS(r, test->a, test->b);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, sum);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, sum ^ UINT64_MAX);
    }
}

void run_test_unsigned_add_three_fits(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    bool fits = UNSIGNED_ADD_THREE_FITS(test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_add_three_fits(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    uint64_t sum = test->a + test->b + test->c;
    uint64_t r = sum ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_ADD_THREE_FITS(r, test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, sum);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, sum ^ UINT64_MAX);
    }
}

void run_test_unsigned_add_fits_capped(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    bool fits = UNSIGNED_ADD_FITS_CAPPED(test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_add_fits_capped(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    uint64_t sum = test->a + test->b;
    uint64_t r = sum ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_ADD_FITS_CAPPED(r, test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, sum);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, sum ^ UINT64_MAX);
    }
}

void run_test_unsigned_subtract_fits(void **state) {
    test_data_t *test = (test_data_t *)*state;
    bool fits = UNSIGNED_SUBTRACT_FITS(test->a, test->b);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_subtract_fits(void **state) {
    test_data_t *test = (test_data_t *)*state;
    uint64_t diff = test->a - test->b;
    uint64_t r = diff ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_SUBTRACT_FITS(r, test->a, test->b);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, diff);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, diff ^ UINT64_MAX);
    }
}

void run_test_assign_unsigned_subtract_fits_capped(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    uint64_t diff = test->a - test->b;
    uint64_t r = diff ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_MULTIPLY_FITS_CAPPED(r, test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, diff);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, diff ^ UINT64_MAX);
    }
}

void run_test_unsigned_multiply_fits_capped(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    bool fits = UNSIGNED_MULTIPLY_FITS_CAPPED(test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_multiply_fits_capped(void **state) {
    test_data_3_t *test = (test_data_3_t *)*state;
    uint64_t prod = test->a * test->b;
    uint64_t r = prod ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_MULTIPLY_FITS_CAPPED(r, test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, prod);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, prod ^ UINT64_MAX);
    }
}

void run_test_unsigned_plus_signed_fits(void **state) {
    test_data_signed_t *test = (test_data_signed_t *)*state;
    bool fits = UNSIGNED_PLUS_SIGNED_FITS(test->a, test->b);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_plus_signed_fits(void **state) {
    test_data_signed_t *test = (test_data_signed_t *)*state;
    uint64_t sum = test->a + test->b;
    uint64_t r = sum ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r, test->a, test->b);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, sum);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, sum ^ UINT64_MAX);
    }
}

void run_test_unsigned_plus_signed_fits_capped(void **state) {
    test_data_3_signed_t *test = (test_data_3_signed_t *)*state;
    bool fits = UNSIGNED_PLUS_SIGNED_FITS_CAPPED(test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
    }
    else {
        assert_false(fits);
    }
}

void run_test_assign_unsigned_plus_signed_fits_capped(void **state) {
    test_data_3_signed_t *test = (test_data_3_signed_t *)*state;
    uint64_t sum = test->a + test->b;
    uint64_t r = sum ^ UINT64_MAX;
    bool fits = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r, test->a, test->b, test->c);
    if (test->fits) {
        assert_true(fits);
        assert_int_equal(r, sum);
    }
    else {
        assert_false(fits);
        assert_int_equal(r, sum ^ UINT64_MAX);
    }
}

int main(void) {
    int ret;
    ret = run_test_table("unsigned_add_fits", run_test_unsigned_add_fits, test_data_name, (void *)test_unsigned_add_fits, sizeof(test_unsigned_add_fits[0]), sizeof(test_unsigned_add_fits) / sizeof(test_unsigned_add_fits[0]));
    ret |= run_test_table("assign_unsigned_add_fits", run_test_assign_unsigned_add_fits, test_data_name, (void *)test_unsigned_add_fits, sizeof(test_unsigned_add_fits[0]), sizeof(test_unsigned_add_fits) / sizeof(test_unsigned_add_fits[0]));
    ret |= run_test_table("unsigned_add_three_fits", run_test_unsigned_add_three_fits, test_data_3_name, (void *)test_unsigned_add_three_fits, sizeof(test_unsigned_add_three_fits[0]), sizeof(test_unsigned_add_three_fits) / sizeof(test_unsigned_add_three_fits[0]));
    ret |= run_test_table("assign_unsigned_add_three_fits", run_test_assign_unsigned_add_three_fits, test_data_3_name, (void *)test_unsigned_add_three_fits, sizeof(test_unsigned_add_three_fits[0]), sizeof(test_unsigned_add_three_fits) / sizeof(test_unsigned_add_three_fits[0]));
    ret |= run_test_table("unsigned_add_fits_capped", run_test_unsigned_add_fits_capped, test_data_3_name, (void *)test_unsigned_add_fits_capped, sizeof(test_unsigned_add_fits_capped[0]), sizeof(test_unsigned_add_fits_capped) / sizeof(test_unsigned_add_fits_capped[0]));
    ret |= run_test_table("assign_unsigned_add_fits_capped", run_test_assign_unsigned_add_fits_capped, test_data_3_name, (void *)test_unsigned_add_fits_capped, sizeof(test_unsigned_add_fits_capped[0]), sizeof(test_unsigned_add_fits_capped) / sizeof(test_unsigned_add_fits_capped[0]));
    ret |= run_test_table("unsigned_subtract_fits", run_test_unsigned_subtract_fits, test_data_name, (void *)test_unsigned_subtract_fits, sizeof(test_unsigned_subtract_fits[0]), sizeof(test_unsigned_subtract_fits) / sizeof(test_unsigned_subtract_fits[0]));
    ret |= run_test_table("unsigned_multiply_fits_capped", run_test_unsigned_multiply_fits_capped, test_data_3_name, (void *)test_unsigned_multiply_fits_capped, sizeof(test_unsigned_multiply_fits_capped[0]), sizeof(test_unsigned_multiply_fits_capped) / sizeof(test_unsigned_multiply_fits_capped[0]));
    ret |= run_test_table("unsigned_plus_signed_fits", run_test_unsigned_plus_signed_fits, test_data_signed_name, (void *)test_unsigned_plus_signed_fits, sizeof(test_unsigned_plus_signed_fits[0]), sizeof(test_unsigned_plus_signed_fits) / sizeof(test_unsigned_plus_signed_fits[0]));
    ret |= run_test_table("unsigned_plus_signed_fits_capped", run_test_unsigned_plus_signed_fits_capped, test_data_3_signed_name, (void *)test_unsigned_plus_signed_fits_capped, sizeof(test_unsigned_plus_signed_fits_capped[0]), sizeof(test_unsigned_plus_signed_fits_capped) / sizeof(test_unsigned_plus_signed_fits_capped[0]));
    ret |= run_test_table("assign_unsigned_plus_signed_fits", run_test_assign_unsigned_plus_signed_fits, test_data_signed_name, (void *)test_unsigned_plus_signed_fits, sizeof(test_unsigned_plus_signed_fits[0]), sizeof(test_unsigned_plus_signed_fits) / sizeof(test_unsigned_plus_signed_fits[0]));
    ret |= run_test_table("assign_unsigned_plus_signed_fits_capped", run_test_assign_unsigned_plus_signed_fits_capped, test_data_3_signed_name, (void *)test_unsigned_plus_signed_fits_capped, sizeof(test_unsigned_plus_signed_fits_capped[0]), sizeof(test_unsigned_plus_signed_fits_capped) / sizeof(test_unsigned_plus_signed_fits_capped[0]));

    return ret;
}
