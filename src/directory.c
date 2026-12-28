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

#include "compat/src_compat.h"

#include "directory.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void directory_entry_init(directory_entry_t *entry) {
    entry->full_name = NULL;
    entry->name = NULL;
    entry->mtime = 0;
    entry->size = 0;
    entry->is_directory = 0;
}

void directory_entry_fini(directory_entry_t *entry) {
    free(entry->full_name);
    entry->full_name = NULL;
    entry->name = NULL;
}

int directory_entry_set(directory_entry_t *entry, const char *directory_name, const char *entry_name, size_t size, time_t mtime, int is_directory, int contains_directory_name) {
    size_t directory_name_length = strlen(directory_name);
    size_t entry_name_length = strlen(entry_name);
    int is_root = directory_name_length == 1 && directory_name[0] == '/';

    directory_entry_fini(entry);
    if (contains_directory_name) {
        if (entry_name_length < directory_name_length || strncmp(entry_name, directory_name, directory_name_length) != 0 || (!is_root && entry_name[directory_name_length] != '/' && entry_name[directory_name_length] != '\0')) {
            errno = EINVAL;
            return -1;
        }
        if (is_directory && entry_name[entry_name_length - 1] != '/') {
            if (asprintf(&entry->full_name, "%s/", entry_name) < 0) {
                entry->full_name = NULL;
                errno = ENOMEM;
            }
        }
        else {
            entry->full_name = strdup(entry_name);
        }
    }
    else {
        if (asprintf(&entry->full_name, "%s%s%s%s", directory_name, (directory_name[0] == '\0' && entry_name[0] == '\0') ? "" : "/", entry_name, is_directory ? "/" : "") < 0) {
            entry->full_name = NULL;
            errno = ENOMEM;
        }
    }
    if (entry->full_name == NULL) {
        return -1;
    }
    entry->name = entry->full_name + directory_name_length + (is_root ? 0 : 1);

    entry->mtime = mtime;
    entry->size = is_directory ? 0 : size;
    entry->is_directory = is_directory;
    return 0;
}
