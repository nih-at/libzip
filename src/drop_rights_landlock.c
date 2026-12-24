/*
  drop_rights_landlock.c -- give up rights using Landlock on Linux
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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* syscall() */
#endif

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "zip.h"

/*
  Sanitizer runtimes start an external symbolizer when they report an
  error, so instrumented builds keep their rights.
*/
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SANITIZED_BUILD
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer)
#define SANITIZED_BUILD
#endif
#endif

/*
  The Landlock interface is defined here instead of taken from
  <linux/landlock.h>, so a binary built with old kernel headers still
  uses everything the kernel it runs on provides. The values are part
  of the stable kernel ABI. Each one is only used if the running kernel
  reports an ABI version that includes it (see limit_to_abi()).
*/
struct ruleset_attr {
    zip_uint64_t handled_access_fs;
    zip_uint64_t handled_access_net; /* ABI 4 */
    zip_uint64_t scoped;             /* ABI 6 */
};

/* The kernel reads 12 bytes, it does not matter if this structure is padded. */
struct path_beneath_attr {
    zip_uint64_t allowed_access;
    zip_int32_t parent_fd;
};

#define BIT(n) ((zip_uint64_t)1 << (n))

#define CREATE_RULESET_VERSION 1U
#define RULE_PATH_BENEATH 1

#define FS_EXECUTE BIT(0)
#define FS_WRITE_FILE BIT(1)
#define FS_READ_FILE BIT(2)
#define FS_READ_DIR BIT(3)
#define FS_REMOVE_DIR BIT(4)
#define FS_REMOVE_FILE BIT(5)
#define FS_MAKE_CHAR BIT(6)
#define FS_MAKE_DIR BIT(7)
#define FS_MAKE_REG BIT(8)
#define FS_MAKE_SOCK BIT(9)
#define FS_MAKE_FIFO BIT(10)
#define FS_MAKE_BLOCK BIT(11)
#define FS_MAKE_SYM BIT(12)
#define FS_REFER BIT(13)        /* ABI 2 */
#define FS_TRUNCATE BIT(14)     /* ABI 3 */
#define FS_IOCTL_DEV BIT(15)    /* ABI 5 */
#define FS_RESOLVE_UNIX BIT(16) /* ABI 9 */

#define NET_BIND_TCP BIT(0)         /* ABI 4 */
#define NET_CONNECT_TCP BIT(1)      /* ABI 4 */
#define NET_BIND_UDP BIT(2)         /* ABI 10 */
#define NET_CONNECT_SEND_UDP BIT(3) /* ABI 10 */

#define SCOPE_ABSTRACT_UNIX_SOCKET BIT(0) /* ABI 6 */
#define SCOPE_SIGNAL BIT(1)               /* ABI 6 */

#define FS_ALL (FS_EXECUTE | FS_WRITE_FILE | FS_READ_FILE | FS_READ_DIR | FS_REMOVE_DIR | FS_REMOVE_FILE | FS_MAKE_CHAR | FS_MAKE_DIR | FS_MAKE_REG | FS_MAKE_SOCK | FS_MAKE_FIFO | FS_MAKE_BLOCK | FS_MAKE_SYM | FS_REFER | FS_TRUNCATE | FS_IOCTL_DEV | FS_RESOLVE_UNIX)

/*
  What a program keeps. Opening a symbolic link, or a file below a
  symbolic link to a directory, only needs the read rights: Landlock
  has no right for following links, FS_MAKE_SYM is about creating them.
  FS_IOCTL_DEV stays allowed for writing because the C library probes a
  character device with an ioctl() when it writes to one.
*/
#define FS_KEEP_READ (FS_READ_FILE | FS_READ_DIR)
#define FS_CHANGE_FILE (FS_WRITE_FILE | FS_TRUNCATE | FS_MAKE_REG | FS_REMOVE_FILE)
#define FS_KEEP_WRITE (FS_CHANGE_FILE | FS_IOCTL_DEV)

/*
  Returns the Landlock ABI version of the running kernel, or 0 if
  Landlock is not available: kernel too old, built without it, disabled
  at boot, or system call denied by a seccomp filter.
*/
static int landlock_abi(void) {
    long abi = syscall(SYS_landlock_create_ruleset, (void *)NULL, (size_t)0, CREATE_RULESET_VERSION);

    return abi > 0 ? (int)abi : 0;
}

/*
  Limits what is denied to what a kernel of this ABI version
  understands. Returns the size of the part of attr that this ABI
  version defines.
*/
static size_t limit_to_abi(struct ruleset_attr *attr, int abi) {
    size_t size = sizeof(*attr);

    if (abi < 10) {
        attr->handled_access_net &= ~(NET_BIND_UDP | NET_CONNECT_SEND_UDP);
    }
    if (abi < 9) {
        attr->handled_access_fs &= ~FS_RESOLVE_UNIX;
    }
    if (abi < 6) {
        attr->scoped = 0;
        size = 2 * sizeof(zip_uint64_t);
    }
    if (abi < 5) {
        attr->handled_access_fs &= ~FS_IOCTL_DEV;
    }
    if (abi < 4) {
        attr->handled_access_net = 0;
        size = sizeof(zip_uint64_t);
    }
    if (abi < 3) {
        attr->handled_access_fs &= ~FS_TRUNCATE;
    }
    if (abi < 2) {
        attr->handled_access_fs &= ~FS_REFER;
    }
    return size;
}

/*
  Denies the accesses described by attr. If writable_directory_fd is not
  -1, the ones that change files are still allowed below that directory.
  Rulesets add up: what an earlier one denies stays denied. If any step
  fails, no new limit is applied.
*/
static void deny(struct ruleset_attr *attr, int writable_directory_fd) {
#ifdef SANITIZED_BUILD
    (void)attr;
    (void)writable_directory_fd;
#else
    struct path_beneath_attr rule;
    const char *preload;
    size_t size;
    int abi, fd;

    /* Preloaded libraries run with the rights of the program and may need more than it does. */
    preload = getenv("LD_PRELOAD");
    if (preload != NULL && preload[0] != '\0') {
        return;
    }
    if ((abi = landlock_abi()) == 0) {
        return;
    }
    size = limit_to_abi(attr, abi);

    /* Every access the ruleset handles is denied everywhere, except where a rule allows it. */
    if ((fd = (int)syscall(SYS_landlock_create_ruleset, attr, size, 0U)) < 0) {
        return;
    }
    if (writable_directory_fd >= 0) {
        memset(&rule, 0, sizeof(rule));
        rule.allowed_access = attr->handled_access_fs & FS_CHANGE_FILE;
        rule.parent_fd = writable_directory_fd;
        if (syscall(SYS_landlock_add_rule, fd, RULE_PATH_BENEATH, &rule, 0U) < 0) {
            close(fd);
            return;
        }
    }
    /* Required to restrict oneself without privileges. */
    if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L) == 0) {
        (void)syscall(SYS_landlock_restrict_self, fd, 0U);
    }
    close(fd);
#endif
}

void drop_rights(unsigned int flags) {
    struct ruleset_attr attr;
    zip_uint64_t keep = FS_KEEP_READ;

    if (flags & DROP_RIGHTS_ALLOW_WRITE) {
        keep |= FS_KEEP_WRITE;
    }

    memset(&attr, 0, sizeof(attr));
    attr.handled_access_fs = FS_ALL & ~keep;
    attr.handled_access_net = NET_BIND_TCP | NET_CONNECT_TCP | NET_BIND_UDP | NET_CONNECT_SEND_UDP;
    attr.scoped = SCOPE_ABSTRACT_UNIX_SOCKET | SCOPE_SIGNAL;

    deny(&attr, -1);
}

void drop_rights_limit_writes(const char *archive_name) {
    struct ruleset_attr attr;
    const char *slash = strrchr(archive_name, '/');
    char *directory;
    size_t length;
    int fd;

    /* Keep the slash, so the root directory needs no special case. */
    length = slash == NULL ? 0 : (size_t)(slash - archive_name) + 1;
    if ((directory = (char *)malloc(length + 2)) == NULL) {
        return;
    }
    memcpy(directory, archive_name, length);
    memcpy(directory + length, ".", 2);
    fd = open(directory, O_PATH | O_DIRECTORY | O_CLOEXEC);
    free(directory);
    if (fd < 0) {
        return;
    }

    memset(&attr, 0, sizeof(attr));
    attr.handled_access_fs = FS_CHANGE_FILE;

    deny(&attr, fd);
    close(fd);
}
