/*
  fd_cloexec.c -- zip_fdopen must not leave the archive descriptor inherited
  Copyright (C) 2026 the libzip developers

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

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>

#include "compat/src_compat.h"

#include "zip.h"

#ifdef _WIN32
#include <io.h>
#define close _close
#define open _open
#else
#include <unistd.h>
#endif

/* Number of open descriptors a child process would inherit, that is, the
   ones without close-on-exec set.  Windows has no exec(), so there is
   nothing to inherit and the count is always zero. */
static int count_inheritable_descriptors(void) {
#ifdef _WIN32
    return 0;
#else
    int count = 0;
    int fd;

    for (fd = 0; fd < 1024; fd++) {
        int flags = fcntl(fd, F_GETFD);
        if (flags < 0 || (flags & FD_CLOEXEC) != 0) {
            continue;
        }
        count++;
    }
    return count;
#endif
}

/* Open the archive through zip_fdopen() and check that the descriptor
   libzip keeps open for it is not inherited by a child process.  The
   flags the caller used for its own open() must not matter. */
static int check(const char *description, int flags, const char *archive) {
    zip_error_t error;
    zip_t *za;
    int before;
    int err;
    int fd;
    int leaked;

    before = count_inheritable_descriptors();

    if ((fd = open(archive, O_RDONLY | flags)) < 0) {
        fprintf(stderr, "%s: can't open '%s'\n", description, archive);
        return 1;
    }

    if ((za = zip_fdopen(fd, ZIP_RDONLY, &err)) == NULL) {
        zip_error_init_with_code(&error, err);
        fprintf(stderr, "%s: can't open zip archive from descriptor: %s\n", description, zip_error_strerror(&error));
        zip_error_fini(&error);
        return 1;
    }

    if (zip_get_num_entries(za, 0) < 1) {
        fprintf(stderr, "%s: archive opened from descriptor has no entries\n", description);
        zip_close(za);
        return 1;
    }

    leaked = count_inheritable_descriptors() - before;

    if (zip_close(za) < 0) {
        fprintf(stderr, "%s: can't close zip archive\n", description);
        return 1;
    }

    if (leaked != 0) {
        fprintf(stderr, "%s: %d descriptor(s) left inheritable\n", description, leaked);
        return 1;
    }

    return 0;
}

int main(int argc, char *argv[]) {
    int errors = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: %s archive\n", argv[0]);
        return 1;
    }

    errors += check("opened without O_CLOEXEC", 0, argv[1]);

#if O_CLOEXEC
    errors += check("opened with O_CLOEXEC", O_CLOEXEC, argv[1]);
#endif

    return errors == 0 ? 0 : 1;
}
