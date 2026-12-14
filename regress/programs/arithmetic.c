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

struct test_data_narrow_signed {
    zip_uint32_t a;
    zip_int64_t b;
    zip_uint32_t cap;
    bool fits_u32;
    bool fits_u64;
    bool fits_capped;
    const char *name;
};
typedef struct test_data_narrow_signed test_data_narrow_signed_t;

struct test_data_u16_signed {
    zip_uint16_t a;
    zip_int32_t b;
    zip_uint16_t cap;
    bool fits_u16;
    bool fits_capped;
    const char *name;
};
typedef struct test_data_u16_signed test_data_u16_signed_t;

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

test_data_narrow_signed_t test_narrow_unsigned_plus_signed[] = {
    {0, 0, 10, true, true, true, "u32_0_0"},
    {0, -1, 10, false, false, false, "u32_0_minus_1"},
    {5, -10, 100, false, false, false, "u32_5_minus_10"},
    {5, INT64_MIN, 100, false, false, false, "u32_5_int64_min"},
    {0x80000000U, -0x80000000LL, 10, true, true, true, "u32_2pow31_int32_min"},
    {0x7fffffffU, -0x80000000LL, 10, false, false, false, "u32_int32_max_int32_min"},
    {0x10, INT64_MAX, 0xffffffffU, false, true, false, "u32_0x10_int64_max"},
    {10, -5, 10, true, true, true, "u32_10_minus_5"},
    {20, -5, 10, true, true, false, "u32_20_minus_5_cap_10"},
    {0xffffffffU, 1, 0xffffffffU, false, true, false, "u32_max_plus_1"},
    {0xffffffffU, -1, 0xffffffffU, true, true, true, "u32_max_minus_1"},
};

test_data_u16_signed_t test_u16_unsigned_plus_signed[] = {
    {0, -1, 10, false, false, "u16_0_minus_1"},
    {5, -10, 100, false, false, "u16_5_minus_10"},
    {5, INT32_MIN, 100, false, false, "u16_5_int32_min"},
    {0x10, INT32_MAX, 0xffffU, false, false, "u16_0x10_int32_max"},
    {0xffffU, 1, 0xffffU, false, false, "u16_max_plus_1"},
    {0xffffU, -1, 0xffffU, true, true, "u16_max_minus_1"},
    {20, -5, 10, true, false, "u16_20_minus_5_cap_10"},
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

const char *test_data_narrow_signed_name(void *state) {
    test_data_narrow_signed_t *test = (test_data_narrow_signed_t *)state;
    return test->name;
}

const char *test_data_u16_signed_name(void *state) {
    test_data_u16_signed_t *test = (test_data_u16_signed_t *)state;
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

void run_test_narrow_unsigned_plus_signed(void **state) {
    test_data_narrow_signed_t *test = (test_data_narrow_signed_t *)*state;
    zip_uint64_t expected64 = (zip_uint64_t)test->a + (zip_uint64_t)test->b;
    zip_uint64_t sentinel64 = expected64 ^ ZIP_UINT64_MAX;
    zip_uint64_t r64 = sentinel64;
    zip_uint32_t expected32 = (zip_uint32_t)expected64;
    zip_uint32_t sentinel32 = expected32 ^ ZIP_UINT32_MAX;
    zip_uint32_t r32 = sentinel32;
    bool fits = UNSIGNED_PLUS_SIGNED_FITS(test->a, test->b);
    bool assigned32 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r32, test->a, test->b);
    bool assigned64 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r64, test->a, test->b);

    assert_true(fits == test->fits_u32);
    if (test->fits_u32) {
        assert_true(assigned32);
        assert_true(r32 == expected32);
    }
    else {
        assert_false(assigned32);
        assert_true(r32 == sentinel32);
    }

    if (test->fits_u64) {
        assert_true(assigned64);
        assert_true(r64 == expected64);
    }
    else {
        assert_false(assigned64);
        assert_true(r64 == sentinel64);
    }

    r32 = sentinel32;
    r64 = sentinel64;
    fits = UNSIGNED_PLUS_SIGNED_FITS_CAPPED(test->a, test->b, test->cap);
    assigned32 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r32, test->a, test->b, test->cap);
    assigned64 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r64, test->a, test->b, test->cap);
    if (test->fits_capped) {
        assert_true(fits);
        assert_true(assigned32);
        assert_true(assigned64);
        assert_true(r32 == expected32);
        assert_true(r64 == expected64);
    }
    else {
        assert_false(fits);
        assert_false(assigned32);
        assert_false(assigned64);
        assert_true(r32 == sentinel32);
        assert_true(r64 == sentinel64);
    }
}

void run_test_u16_unsigned_plus_signed(void **state) {
    test_data_u16_signed_t *test = (test_data_u16_signed_t *)*state;
    zip_uint16_t expected16 = (zip_uint16_t)((zip_uint64_t)test->a + (zip_uint64_t)(zip_int64_t)test->b);
    zip_uint16_t sentinel16 = (zip_uint16_t)(expected16 ^ ZIP_UINT16_MAX);
    zip_uint16_t r16 = sentinel16;
    bool fits = UNSIGNED_PLUS_SIGNED_FITS(test->a, test->b);
    bool assigned16 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r16, test->a, test->b);

    assert_true(fits == test->fits_u16);
    if (test->fits_u16) {
        assert_true(assigned16);
        assert_true(r16 == expected16);
    }
    else {
        assert_false(assigned16);
        assert_true(r16 == sentinel16);
    }

    r16 = sentinel16;
    fits = UNSIGNED_PLUS_SIGNED_FITS_CAPPED(test->a, test->b, test->cap);
    assigned16 = ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r16, test->a, test->b, test->cap);
    if (test->fits_capped) {
        assert_true(fits);
        assert_true(assigned16);
        assert_true(r16 == expected16);
    }
    else {
        assert_false(fits);
        assert_false(assigned16);
        assert_true(r16 == sentinel16);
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
    ret |= run_test_table("narrow_unsigned_plus_signed", run_test_narrow_unsigned_plus_signed, test_data_narrow_signed_name, (void *)test_narrow_unsigned_plus_signed, sizeof(test_narrow_unsigned_plus_signed[0]), sizeof(test_narrow_unsigned_plus_signed) / sizeof(test_narrow_unsigned_plus_signed[0]));
    ret |= run_test_table("u16_unsigned_plus_signed", run_test_u16_unsigned_plus_signed, test_data_u16_signed_name, (void *)test_u16_unsigned_plus_signed, sizeof(test_u16_unsigned_plus_signed[0]), sizeof(test_u16_unsigned_plus_signed) / sizeof(test_u16_unsigned_plus_signed[0]));

    return ret;
}
