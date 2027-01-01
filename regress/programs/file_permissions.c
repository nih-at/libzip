/*
  file_permissions.c -- test that replacing an archive does not extend access to it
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

#include "zip.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "cmocka_utilities.h"

/* This can't be tested with zipsh_regress, since it depends on the owner and group of the archive and the user running the test. */

#define OWNER 1234
#define GROUP 2345
#define OTHER_USER 3456
#define OTHER_GROUP 4567

typedef struct test_data {
    const char *name;
    bool as_root; /* modify archive as root, otherwise as OTHER_USER, who is not a member of GROUP */
    mode_t mode;
    uid_t expected_uid;
    gid_t expected_gid;
    mode_t expected_mode;
} test_data_t;

static test_data_t test_root[] = {
    {"root_keeps_owner", true, 0640, OWNER, GROUP, 0640},
    {"root_keeps_setid", true, 06755, OWNER, GROUP, 06755},
    {"other_drops_group", false, 0664, OTHER_USER, OTHER_GROUP, 0644},
    {"other_drops_setid", false, 06775, OTHER_USER, OTHER_GROUP, 0755},
};

static const char *test_name(void *state) {
    return ((test_data_t *)state)->name;
}

static void create_archive(const char *name, uid_t uid, gid_t gid, mode_t mode) {
    /* empty archive */
    static const char data[22] = "PK\005\006";
    int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, 0600);

    assert_true(fd >= 0);
    assert_int_equal(write(fd, data, sizeof(data)), sizeof(data));
    assert_int_equal(fchown(fd, uid, gid), 0);
    assert_int_equal(fchmod(fd, mode), 0);
    assert_int_equal(close(fd), 0);
}

static bool modify_archive(const char *name) {
    zip_t *za = zip_open(name, 0, NULL);

    if (za == NULL) {
        return false;
    }
    if (zip_dir_add(za, "directory", 0) < 0 || zip_close(za) < 0) {
        zip_discard(za);
        return false;
    }
    return true;
}

static void check_archive(const char *name, uid_t uid, gid_t gid, mode_t mode) {
    struct stat st;

    assert_int_equal(stat(name, &st), 0);
    assert_true(st.st_size > 22);
    assert_int_equal(st.st_uid, uid);
    assert_int_equal(st.st_gid, gid);
    assert_int_equal(st.st_mode & 07777, mode);
}

/* A user can only change the group to one they belong to, so this works without special privileges. */
static void run_supplementary_group(void **state) {
    gid_t groups[256];
    int i, n;

    (void)state;
    n = getgroups(sizeof(groups) / sizeof(groups[0]), groups);
    for (i = 0; i < n; i++) {
        if (groups[i] != getegid()) {
            break;
        }
    }
    if (i >= n) {
        skip();
    }

    (void)remove("test.zip");
    create_archive("test.zip", geteuid(), groups[i], 0640);
    assert_true(modify_archive("test.zip"));
    check_archive("test.zip", geteuid(), groups[i], 0640);
}

static void run_root(void **state) {
    test_data_t *test = (test_data_t *)*state;
    bool ok;

    if (geteuid() != 0) {
        skip();
    }

    (void)remove("test.zip");
    create_archive("test.zip", OWNER, GROUP, test->mode);

    if (test->as_root) {
        ok = modify_archive("test.zip");
    }
    else {
        gid_t groups[256];
        gid_t gid = getegid();
        int n = getgroups(sizeof(groups) / sizeof(groups[0]), groups);

        assert_true(n >= 0);
        assert_int_equal(setgroups(0, NULL), 0);
        assert_int_equal(setegid(OTHER_GROUP), 0);
        assert_int_equal(seteuid(OTHER_USER), 0);
        ok = modify_archive("test.zip");
        assert_int_equal(seteuid(0), 0);
        assert_int_equal(setegid(gid), 0);
        assert_int_equal(setgroups((size_t)n, groups), 0);
    }

    assert_true(ok);
    check_archive("test.zip", test->expected_uid, test->expected_gid, test->expected_mode);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(run_supplementary_group),
    };
    char directory[] = "file_permissions.XXXXXX";
    int failed;

    /* OTHER_USER has to be able to create files. Some systems use the group of the directory for new files. */
    if (mkdtemp(directory) == NULL || (geteuid() == 0 && chown(directory, 0, OTHER_GROUP) < 0) || chmod(directory, 0777) < 0 || chdir(directory) < 0) {
        fprintf(stderr, "can't create test directory: %s\n", strerror(errno));
        return 1;
    }

    failed = cmocka_run_group_tests(tests, NULL, NULL);
    failed += run_test_table("file_permissions_root", run_root, test_name, test_root, sizeof(test_root[0]), sizeof(test_root) / sizeof(test_root[0]));

    (void)remove("test.zip");
    if (chdir("..") == 0) {
        (void)rmdir(directory);
    }

    return failed;
}
