/*
  drop_rights_seatbelt.c -- give up rights using the macOS sandbox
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

#include <sandbox.h>
#include <stdlib.h>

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
  The profiles follow drop_rights_landlock.c. They also deny looking up
  system services, which could act on behalf of the program. A later
  rule overrides an earlier one. Denied accesses are not logged.
*/
#define PROFILE_READ                                  \
    "(version 1)"                                     \
    "(allow default)"                                 \
    "(deny file-write* (with no-log))"                \
    "(deny process-exec* process-fork (with no-log))" \
    "(deny network* (with no-log))"                   \
    "(deny mach-lookup (with no-log))"                \
    "(deny signal (with no-log))"                     \
    "(allow signal (target self))"

/*
  What a program that writes archives keeps. Replacing an archive that
  is a symbolic link removes the link. Output can go to a character
  device or a FIFO.
*/
#define PROFILE_WRITE                                \
    PROFILE_READ                                     \
    "(allow file-write* (vnode-type REGULAR-FILE))"  \
    "(allow file-write-unlink (vnode-type SYMLINK))" \
    "(allow file-write-data (vnode-type CHARACTER-DEVICE FIFO))"

void drop_rights(unsigned int flags) {
#ifdef SANITIZED_BUILD
    (void)flags;
#else
    const char *preload;
    char *error = NULL;

    /* Preloaded libraries run with the rights of the program and may need more than it does. */
    preload = getenv("DYLD_INSERT_LIBRARIES");
    if (preload != NULL && preload[0] != '\0') {
        return;
    }

    /*
      sandbox_init() is marked as deprecated, but there is no replacement
      for programs that are not part of an application bundle.
    */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    if (sandbox_init((flags & DROP_RIGHTS_ALLOW_WRITE) ? PROFILE_WRITE : PROFILE_READ, 0, &error) != 0) {
        sandbox_free_error(error);
    }
#pragma clang diagnostic pop
#endif
}
