/*
  drop_rights_seatbelt.c -- test that drop_rights() denies what it should and nothing else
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

#include "drop_rights.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define EXIT_SKIPPED 77

#define FILE_NAME "drop_rights.file"
#define NEW_NAME "drop_rights.new"
#define LINK_NAME "drop_rights.link"
#define OTHER_LINK_NAME "drop_rights.link2"
#define DIRECTORY_NAME "drop_rights.dir"

extern char **environ;

static int failed = 0;

static void check(const char *mode, const char *what, int got, int expected) {
    if (got != expected) {
        printf("%s: %s is %s\n", mode, what, got ? "allowed" : "denied");
        failed = 1;
    }
}

static int can_open(const char *name, int flags) {
    int fd = open(name, flags, 0644);

    if (fd < 0) {
        return 0;
    }
    close(fd);
    return 1;
}

static int can_run(void) {
    char *arguments[2];
    char name[] = "/usr/bin/true";
    pid_t pid;
    int status;

    arguments[0] = name;
    arguments[1] = NULL;
    if (posix_spawn(&pid, name, NULL, NULL, arguments, environ) != 0) {
        return 0;
    }
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* The connection is refused if it is not denied: nothing listens on a port that is only bound. */
static int can_connect(int fd, const struct sockaddr *address, socklen_t length) {
    return connect(fd, address, length) == 0 || errno != EPERM;
}

static void cleanup(void) {
    (void)unlink(FILE_NAME);
    (void)unlink(NEW_NAME);
    (void)unlink(LINK_NAME);
    (void)unlink(OTHER_LINK_NAME);
    (void)rmdir(DIRECTORY_NAME);
}

static int test_mode(const char *mode, unsigned int flags) {
    int may_write = (flags & DROP_RIGHTS_ALLOW_WRITE) != 0;
    struct sockaddr_storage address;
    socklen_t length = sizeof(address);
    int bound, client;

    memset(&address, 0, sizeof(address));
    address.ss_family = AF_INET;
    if ((bound = socket(AF_INET, SOCK_STREAM, 0)) < 0 || (client = socket(AF_INET, SOCK_STREAM, 0)) < 0 || bind(bound, (struct sockaddr *)&address, sizeof(struct sockaddr_in)) < 0 || getsockname(bound, (struct sockaddr *)&address, &length) < 0 || !can_open(FILE_NAME, O_CREAT | O_WRONLY) || symlink(FILE_NAME, LINK_NAME) < 0) {
        perror("setup failed");
        return 1;
    }

    drop_rights(flags);

    check(mode, "reading a file", can_open(FILE_NAME, O_RDONLY), 1);
    check(mode, "reading a directory", can_open(".", O_RDONLY), 1);
    check(mode, "writing a file", can_open(FILE_NAME, O_WRONLY), may_write);
    check(mode, "creating a file", can_open(NEW_NAME, O_CREAT | O_EXCL | O_WRONLY), may_write);
    check(mode, "replacing a symbolic link", rename(FILE_NAME, LINK_NAME) == 0, may_write);
    check(mode, "removing a file", unlink(NEW_NAME) == 0, may_write);
    check(mode, "creating a symbolic link", symlink(FILE_NAME, OTHER_LINK_NAME) == 0, 0);
    check(mode, "creating a directory", mkdir(DIRECTORY_NAME, 0755) == 0, 0);
    check(mode, "running a program", can_run(), 0);
    check(mode, "connecting to a server", can_connect(client, (struct sockaddr *)&address, length), 0);

    return failed;
}

int main(void) {
    static const unsigned int modes[] = {0, DROP_RIGHTS_ALLOW_WRITE};
    static const char *const names[] = {"read", "write"};
    const char *preload = getenv("DYLD_INSERT_LIBRARIES");
    int result = 0;
    size_t i;

    if (preload != NULL && preload[0] != '\0') {
        return EXIT_SKIPPED;
    }

    /* Rights cannot be regained, so each mode needs its own process. */
    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        pid_t pid;
        int status;

        cleanup();
        if ((pid = fork()) < 0) {
            perror("fork failed");
            return 1;
        }
        if (pid == 0) {
            result = test_mode(names[i], modes[i]);
            fflush(stdout);
            _exit(result);
        }
        if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            result = 1;
        }
    }
    cleanup();

    return result;
}
