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

#include "cmocka_utilities.h"

#include <stdio.h>
#include <string.h>

int run_test_table(const char *name, test_table_function_t test_function, test_table_name_function_t name_function, void *data, size_t size, size_t count) {
    struct CMUnitTest *tests;
    char test_name[512];

    tests = (struct CMUnitTest *)malloc(sizeof(struct CMUnitTest) * count);
    if (tests == NULL) {
        /* TODO: handle memory allocation failure */
        return -1;
    }

    for (size_t i = 0; i < count; i++) {
        void *state = (void *)((char *)data + i * size);
        const char *test_suffix = NULL;
        if (name_function != NULL) {
            test_suffix = name_function(state);
        }
        if (test_suffix == NULL) {
            snprintf(test_name, 512, "%s_%zu", name, i);
        }
        else {
            snprintf(test_name, 512, "%s_%s", name, test_suffix);
        }
        tests[i].name = strdup(test_name);
        tests[i].test_func = test_function;
        tests[i].setup_func = NULL;
        tests[i].teardown_func = NULL;
        tests[i].initial_state = state;
    }

    int result = _cmocka_run_group_tests(name, tests, count, NULL, NULL);

    for (size_t i = 0; i < count; i++) {
        free((void *)tests[i].name);
    }
    free(tests);
    return result;
}


static bool string_equal_save_display_error(const char *const left, const char *const right) {
    if (left == NULL && right == NULL) {
        return true;
    }
    if (left == NULL || right == NULL) {
        cmocka_print_error("\"%s\" != \"%s\"\n", left ? left : "NULL", right ? right : "NULL");
        return false;
    }
    if (strcmp(left, right) == 0) {
        return true;
    }
    cmocka_print_error("\"%s\" != \"%s\"\n", left, right);
    return false;
}

static bool string_not_equal_save_display_error(const char *const left, const char *const right) {
    if (left == NULL && right == NULL) {
        cmocka_print_error("NULL == NULL\n");
        return false;
    }
    if (left == NULL || right == NULL) {
        return true;
    }
    if (strcmp(left, right) != 0) {
        return true;
    }
    cmocka_print_error("\"%s\" == \"%s\"\n", left, right);
    return false;
}

void _assert_string_equal_save(const char *const a, const char *const b, const char *const file, const size_t line) {
    if (!string_equal_save_display_error(a, b)) {
        _fail(file, (int)line);
    }
}

void _assert_string_not_equal_save(const char *const a, const char *const b, const char *const file, const size_t line) {
    if (!string_not_equal_save_display_error(a, b)) {
        _fail(file, (int)line);
    }
}
