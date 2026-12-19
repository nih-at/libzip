#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <zip.h>

#include "cmocka_utilities.h"

/* Count the descriptors that a child process would inherit, i.e. the ones
   without close-on-exec set. */
static int count_inheritable_fds(void) {
    int count = 0;

    for (int fd = 3; fd < 1024; fd++) {
        int flags = fcntl(fd, F_GETFD);
        if (flags < 0) {
            continue;
        }
        if ((flags & FD_CLOEXEC) == 0) {
            count++;
        }
    }
    return count;
}

static void test_zip_fdopen_does_not_expose_the_archive_to_children(void **state) {
    const char *path = "fd_cloexec.zip";
    int err = 0;
    int fd;
    int before;
    int after;
    zip_t *za;
    zip_source_t *source;

    (void)state;

    za = zip_open(path, ZIP_CREATE | ZIP_TRUNCATE, &err);
    assert_non_null(za);
    source = zip_source_buffer(za, "hello", 5, 0);
    assert_non_null(source);
    assert_true(zip_file_add(za, "test.txt", source, 0) >= 0);
    assert_int_equal(zip_close(za), 0);

    before = count_inheritable_fds();

    fd = open(path, O_RDONLY);
    assert_true(fd >= 0);
    za = zip_fdopen(fd, ZIP_RDONLY, &err);
    assert_non_null(za);

    after = count_inheritable_fds();
    assert_int_equal(after, before);

    zip_close(za);
    unlink(path);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_zip_fdopen_does_not_expose_the_archive_to_children),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
