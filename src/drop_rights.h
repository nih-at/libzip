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
 * This is best effort: if the system cannot drop rights, the program
 * runs as before.
 *
 * @param flags Bitwise or of DROP_RIGHTS_ALLOW_* flags.
 */
void drop_rights(unsigned int flags);

/**
 * Irrevocably limit opening files for writing, and creating, renaming,
 * and removing files, to the directory of an archive and all
 * directories below it. This includes devices: `/dev/null` cannot be
 * opened for writing either. Files that are already open remain usable.
 *
 * libzip writes a temporary file next to the archive and renames it, so
 * access to the archive itself would not be enough. If the archive is a
 * symbolic link, the directory of the link is used: libzip replaces the
 * link, and a target in another directory cannot be written.
 *
 * Call this once, in addition to drop_rights(), when the name of the
 * archive is known and before opening it. This is best effort: if the
 * system does not support it or the limit cannot be set up, no new limit
 * is applied. Linux before 6.2 cannot limit truncating files.
 *
 * @param archive_name Name of the only archive the program writes.
 */
void drop_rights_limit_writes(const char *archive_name);

#endif /* HAD_DROP_RIGHTS_H */
