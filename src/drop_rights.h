#ifndef HAD_DROP_RIGHTS_H
#define HAD_DROP_RIGHTS_H

/*
  drop_rights.h -- let a program give up the rights it does not need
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

#ifdef _WIN32
/* Sanitizer runtimes may need to start a symbolizer. */
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define DROP_RIGHTS_SANITIZED
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer)
#define DROP_RIGHTS_SANITIZED
#endif
#endif
#endif

/**
 * Flags for drop_rights(): what the program still needs to do.
 * Reading files and directories is always kept.
 */
/** Create, write, rename, and remove regular files. */
#define DROP_RIGHTS_ALLOW_WRITE 1u

/**
 * Irrevocably give up the rights the program does not need, so a bug
 * triggered by a hostile archive can do less harm. After the call, the
 * program can read files and directories and, if allowed by `flags`,
 * write regular files. Running other programs, network access, and
 * creating anything but regular files are denied, as far as the system
 * supports it. Files that are already open remain usable.
 *
 * On Windows, both modes restrict child processes, dynamic code, legacy
 * extension points and loading remote or low-integrity images. They do
 * not restrict ordinary file access or network connections.
 *
 * This is best effort: if the system cannot drop rights, the program
 * runs as before.
 *
 * @param flags Bitwise or of DROP_RIGHTS_ALLOW_* flags.
 */
void drop_rights(unsigned int flags);

#endif /* HAD_DROP_RIGHTS_H */
