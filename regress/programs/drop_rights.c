/*
  drop_rights.c -- verify drop_rights() confinement behavior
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

#include "config.h"

#include "cmocka_utilities.h"
#include "drop_rights.h"

#if defined(HAVE_SECCOMP) && !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__) && (defined(__x86_64__) || defined(__i386__) || defined(__aarch64__) || defined(__arm__) || (defined(__riscv) && defined(__riscv_xlen) && (__riscv_xlen == 64)) || (defined(__powerpc64__) && !defined(WORDS_BIGENDIAN)) || defined(__s390x__))
#if defined(__has_feature)
#if !__has_feature(address_sanitizer) && !__has_feature(memory_sanitizer) && !__has_feature(thread_sanitizer)
#define TEST_SECCOMP_LIVE
#endif
#else
#define TEST_SECCOMP_LIVE
#endif
#endif

#ifdef TEST_SECCOMP_LIVE
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <linux/seccomp.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static int seccomp_filter_available(void) {
    const char *preload;

    preload = getenv("LD_PRELOAD");
    if (preload != NULL && preload[0] != '\0') {
        return 0;
    }
#ifdef SECCOMP_GET_ACTION_AVAIL
    {
        unsigned int action = SECCOMP_RET_ERRNO;

        if (syscall(SYS_seccomp, SECCOMP_GET_ACTION_AVAIL, 0U, &action) == 0) {
            return 1;
        }
        return 0;
    }
#else
    return prctl(PR_GET_SECCOMP, 0L, 0L, 0L, 0L) != -1;
#endif
}

static int run_child_check(unsigned int flags, int (*check_fn)(void)) {
    pid_t pid;
    int status;

    pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        int rc;

        drop_rights(flags);
        rc = check_fn();
        _exit(rc);
    }

    if (waitpid(pid, &status, 0) < 0) {
        return -1;
    }
    if (!WIFEXITED(status)) {
        return -1;
    }
    return WEXITSTATUS(status);
}

static int check_readonly_confinement(void) {
    char true_path[] = "/bin/true";
    char *argv_true[2];
    char *envp_empty[1];
    pid_t pid;
    int fd;

    argv_true[0] = true_path;
    argv_true[1] = NULL;
    envp_empty[0] = NULL;

    /* Network socket must fail with EPERM. */
    errno = 0;
    if (socket(AF_INET, SOCK_STREAM, 0) != -1 || errno != EPERM) {
        return 1;
    }

    /* Process creation must fail with EPERM. */
    errno = 0;
    pid = fork();
    if (pid == 0) {
        _exit(2);
    }
    if (pid != -1 || errno != EPERM) {
        return 2;
    }

    /* Program execution must fail with EPERM. */
    errno = 0;
    if (execve(true_path, argv_true, envp_empty) != -1 || errno != EPERM) {
        return 3;
    }

    /* Symlink and directory creation must fail with EPERM (intercepted before VFS). */
    errno = 0;
    if (symlink("/dev/null", "/dev/null/libzip_drop_rights_test") != -1 || errno != EPERM) {
        return 4;
    }
    errno = 0;
    if (mkdir("/dev/null/libzip_drop_rights_test", 0700) != -1 || errno != EPERM) {
        return 10;
    }

    /* Write open must fail with EPERM in read-only mode. */
    errno = 0;
    fd = open("/dev/null", O_WRONLY);
    if (fd != -1 || errno != EPERM) {
        if (fd >= 0) {
            close(fd);
        }
        return 5;
    }

    /* Unlink must fail with EPERM (intercepted before VFS) in read-only mode. */
    errno = 0;
    if (unlink("/dev/null/libzip_drop_rights_test") != -1 || errno != EPERM) {
        return 6;
    }

#ifdef __NR_memfd_create
    /* memfd_create must fail with EPERM. */
    errno = 0;
    if (syscall(__NR_memfd_create, "libzip_test", 0U) != -1 || errno != EPERM) {
        return 7;
    }
#endif

    /* Read-only open must still succeed. */
    fd = open("/dev/null", O_RDONLY);
    if (fd < 0) {
        return 8;
    }
    close(fd);

    /* Read-only directory open must still succeed (O_DIRECTORY must not be blocked). */
    fd = open(".", O_RDONLY | O_DIRECTORY);
    if (fd < 0) {
        return 9;
    }
    close(fd);

    return 0;
}

static int check_readwrite_confinement(void) {
    char true_path[] = "/bin/true";
    char *argv_true[2];
    char *envp_empty[1];
    pid_t pid;
    int fd;

    argv_true[0] = true_path;
    argv_true[1] = NULL;
    envp_empty[0] = NULL;

    /* Network socket must still fail with EPERM. */
    errno = 0;
    if (socket(AF_INET, SOCK_STREAM, 0) != -1 || errno != EPERM) {
        return 1;
    }

    /* Process creation must still fail with EPERM. */
    errno = 0;
    pid = fork();
    if (pid == 0) {
        _exit(2);
    }
    if (pid != -1 || errno != EPERM) {
        return 2;
    }

    /* Program execution must still fail with EPERM. */
    errno = 0;
    if (execve(true_path, argv_true, envp_empty) != -1 || errno != EPERM) {
        return 3;
    }

    /* Symlink and directory creation must still fail with EPERM. */
    errno = 0;
    if (symlink("/dev/null", "/dev/null/libzip_drop_rights_test") != -1 || errno != EPERM) {
        return 4;
    }
    errno = 0;
    if (mkdir("/dev/null/libzip_drop_rights_test", 0700) != -1 || errno != EPERM) {
        return 7;
    }

#ifdef __NR_memfd_create
    /* memfd_create must still fail with EPERM. */
    errno = 0;
    if (syscall(__NR_memfd_create, "libzip_test", 0U) != -1 || errno != EPERM) {
        return 5;
    }
#endif

    /* Write open must succeed when DROP_RIGHTS_ALLOW_WRITE is set. */
    fd = open("/dev/null", O_WRONLY);
    if (fd < 0) {
        return 6;
    }
    close(fd);

    return 0;
}
#endif /* TEST_SECCOMP_LIVE */

static void test_drop_rights_readonly(void **state) {
    (void)state;
#ifdef TEST_SECCOMP_LIVE
    if (!seccomp_filter_available()) {
        return;
    }
    assert_int_equal(run_child_check(0, check_readonly_confinement), 0);
#endif
}

static void test_drop_rights_readwrite(void **state) {
    (void)state;
#ifdef TEST_SECCOMP_LIVE
    if (!seccomp_filter_available()) {
        return;
    }
    assert_int_equal(run_child_check(DROP_RIGHTS_ALLOW_WRITE, check_readwrite_confinement), 0);
#endif
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_drop_rights_readonly),
        cmocka_unit_test(test_drop_rights_readwrite),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
