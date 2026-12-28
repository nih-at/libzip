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
#include <fts.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct directory {
    char *paths[2];
    int need_mtime;
    FTS *fts;
    directory_entry_t entry;

    const char *error_message;
    char *error_message_buffer;
};

static void set_error_message(directory_t *dir, const char *message) {
    free(dir->error_message_buffer);
    dir->error_message_buffer = NULL;
    dir->error_message = message;
}

static void set_error_message_fmt(directory_t *dir, const char *format, ...) {
    va_list args;
    va_start(args, format);
    char *buffer;
    if (vasprintf(&buffer, format, args) < 0) {
        set_error_message(dir, "out of memory");
    }
    else {
        free(dir->error_message_buffer);
        dir->error_message_buffer = buffer;
        dir->error_message = buffer;
    }
    va_end(args);
}


directory_t *directory_new(const char *path, int need_mtime) {
    directory_t *dir = NULL;
    size_t path_len;

    if ((dir = (directory_t *)malloc(sizeof(directory_t))) == NULL) {
        return NULL;
    }
    dir->paths[0] = NULL;
    dir->paths[1] = NULL;
    dir->fts = NULL;
    directory_entry_init(&dir->entry);
    dir->need_mtime = need_mtime;
    dir->error_message = NULL;
    dir->error_message_buffer = NULL;

    if (path == NULL || *path == '\0') {
        set_error_message(dir, "can't open directory '': invalid name");
        return dir;
    }

    if ((dir->paths[0] = strdup(path)) == NULL) {
        directory_free(dir);
        return NULL;
    }
    path_len = strlen(path);
    while (path_len > 1 && dir->paths[0][path_len - 1] == '/') {
        path_len -= 1;
    }
    dir->paths[0][path_len] = '\0';
    return dir;
}


int directory_open(directory_t *dir) {
    int flags = FTS_NOCHDIR | FTS_LOGICAL;
    if (!dir->need_mtime) {
        flags |= FTS_NOSTAT;
    }

    if (dir->fts != NULL) {
        set_error_message(dir, "directory already open");
        return -1;
    }

    if (dir->paths[0] == NULL) {
        set_error_message(dir, "can't open directory '': invalid name");
        return -1;
    }

    if ((dir->fts = fts_open(dir->paths, flags, NULL)) == NULL) {
        set_error_message_fmt(dir, "can't open directory '%s': %s", dir->paths[0], strerror(errno));
        return -1;
    }
    return 0;
}
int directory_close(directory_t *dir) {
    int ret;

    if (dir->fts == NULL) {
        return 0;
    }

    ret = fts_close(dir->fts);
    dir->fts = NULL;

    if (ret < 0) {
        set_error_message_fmt(dir, "can't close directory '%s': %s", dir->paths[0], strerror(errno));
        return -1;
    }
    return 0;
}

void directory_free(directory_t *dir) {
    if (!dir) {
        return;
    }
    (void)directory_close(dir);
    directory_entry_fini(&dir->entry);
    free(dir->paths[0]);
    free(dir->error_message_buffer);
    free(dir);
}

const directory_entry_t *directory_next_entry(directory_t *dir) {
    FTSENT *fts_entry;

    if (dir->fts == NULL) {
        set_error_message(dir, "directory not open");
        return NULL;
    }

    errno = 0;
    while ((fts_entry = fts_read(dir->fts)) != NULL) {
        switch (fts_entry->fts_info) {
        case FTS_DOT:
        case FTS_DP:
        case FTS_DEFAULT:
        case FTS_SL:
        case FTS_NSOK:
            continue;

        case FTS_DC:
        case FTS_DNR:
        case FTS_ERR:
        case FTS_NS:
        case FTS_SLNONE:
            set_error_message_fmt(dir, "can't read directory '%s': %s", fts_entry->fts_path, strerror(errno));
            return NULL;

        case FTS_D:
        case FTS_F: {
            time_t mtime = 0;
            size_t size = 0;
            if (fts_entry->fts_statp != NULL) {
                size = (size_t)fts_entry->fts_statp->st_size;
                mtime = fts_entry->fts_statp->st_mtime;
            }
            if (directory_entry_set(&dir->entry, dir->paths[0], fts_entry->fts_path, size, mtime, fts_entry->fts_info == FTS_D, 1) < 0) {
                set_error_message_fmt(dir, "can't set directory entry for '%s': %s", fts_entry->fts_path, strerror(errno));
                return NULL;
            }

            return &dir->entry;
        }
        }
    }

    if (errno != 0) {
        set_error_message_fmt(dir, "error reading directory '%s': %s", dir->paths[0], strerror(errno));
    }
    return NULL;
}


const char *directory_error_message(directory_t *dir) {
    return dir->error_message ? dir->error_message : "no error";
}

int directory_ok(directory_t *dir) {
    return dir->error_message == NULL;
}
