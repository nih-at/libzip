/*
  zip_modify_fuzzer.c -- fuzz the archive modification and undo APIs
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
/*
  Coverage gap addressed:
    The existing fuzzers either only read archives or only build new
    ones from scratch.  None of them drives the modification APIs that
    operate on an existing archive, nor the undo APIs:

      - zip_file_replace()             (replace entry data in place)
      - zip_unchange()/zip_unchange_all()/zip_unchange_archive()
      - zip_file_extra_field_delete()/_by_id()
      - zip_file_extra_fields_count()/_count_by_id()
      - zip_file_set_external_attributes()
      - zip_file_set_mtime()

    Modifying an archive that was opened from existing data also
    exercises the clone/unchanged-offset machinery in zip_close(),
    which building an archive from scratch never reaches.

  Strategy:
    Try to open the fuzz input as an existing archive; if that fails,
    build a fresh archive with the input as a single entry.  Then drive
    a sequence of modification operations chosen from the fuzz bytes
    (replace, delete, rename, unchange, extra-field set/delete/count,
    attributes, mtime, comments, compression) and serialize the result
    with zip_close().  The freshly written archive is reopened and read
    back so malformed structures produced by the write path are also
    exercised on the read path.
*/

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <zip.h>

#include "fuzz_stream.h"

static const char *PASSWORD = "fuzzpw";

static void
make_name(stream_t *st, char *name, size_t namesize) {
    size_t nlen = u8(st) % (zip_uint16_t)(namesize - 1);
    size_t k;
    for (k = 0; k < nlen; k++) {
        /* avoid embedded NUL so it stays a valid C string */
        name[k] = (char)(u8(st) | 0x01);
    }
    name[nlen] = '\0';
    if (name[0] == '\0') {
        name[0] = 'f';
        name[1] = '\0';
    }
}

/* Create a buffer source from a slice of the fuzz input; returns NULL
   on allocation failure.  The caller owns the source until it is
   successfully passed to the archive. */
static zip_source_t *
make_source(zip_t *za, stream_t *st, size_t max) {
    size_t dlen;
    const uint8_t *slice = take(st, u16(st) % max, &dlen);
    void *buf = malloc(dlen ? dlen : 1);
    zip_source_t *fs;

    if (buf == NULL) {
        return NULL;
    }
    if (dlen) {
        memcpy(buf, slice, dlen);
    }
    /* freep = 1: libzip owns buf and frees it with the source */
    fs = zip_source_buffer(za, buf, dlen, 1);
    if (fs == NULL) {
        free(buf);
    }
    return fs;
}

#ifdef __cplusplus
extern "C" {
#endif

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    zip_error_t error;
    zip_source_t *src;
    zip_t *za;
    stream_t st;
    int nops, i;

    zip_error_init(&error);

    st.p = data;
    st.len = size;
    st.pos = 0;

    /* Try to modify the fuzz input as an existing archive. */
    src = zip_source_buffer_create(data, size, 0, &error);
    if (src == NULL) {
        zip_error_fini(&error);
        return 0;
    }
    /* Keep one reference so the buffer survives zip_close() and can be
       reopened for the read-back below. */
    zip_source_keep(src);

    za = zip_open_from_source(src, 0, &error);
    if (za == NULL) {
        /* Not a valid archive: build a fresh one with the input as data.
           The open failed, so we still own both references. */
        zip_source_free(src); /* release our keep reference */
        zip_source_free(src); /* release our original reference */
        zip_error_fini(&error);

        src = zip_source_buffer_create(NULL, 0, 0, &error);
        if (src == NULL) {
            return 0;
        }
        zip_source_keep(src);
        za = zip_open_from_source(src, ZIP_TRUNCATE, &error);
        if (za == NULL) {
            zip_source_free(src); /* release our keep reference */
            zip_source_free(src); /* release our original reference */
            zip_error_fini(&error);
            return 0;
        }
        zip_error_fini(&error);

        zip_source_t *fs = make_source(za, &st, 4096);
        if (fs != NULL) {
            char name[64];
            make_name(&st, name, sizeof(name));
            if (zip_file_add(za, name, fs, ZIP_FL_OVERWRITE | ZIP_FL_ENC_GUESS) < 0) {
                zip_source_free(fs);
            }
        }
    }
    else {
        zip_error_fini(&error);
    }

    zip_set_default_password(za, PASSWORD);

    nops = (int)(u8(&st) % 32) + 1;
    for (i = 0; i < nops && st.pos < st.len; i++) {
        zip_int64_t n = zip_get_num_entries(za, 0);
        zip_uint64_t idx;
        char name[64];
        uint8_t op;

        if (n <= 0) {
            idx = 0;
        }
        else {
            idx = u16(&st) % (zip_uint64_t)n;
        }
        make_name(&st, name, sizeof(name));
        op = u8(&st) % 12;

        switch (op) {
        case 0: {
            /* replace entry data */
            zip_source_t *fs = make_source(za, &st, 4096);
            if (fs == NULL) {
                break;
            }
            if (zip_file_replace(za, idx, fs, ZIP_FL_OVERWRITE) < 0) {
                zip_source_free(fs);
            }
            break;
        }
        case 1:
            zip_delete(za, idx);
            break;
        case 2:
            zip_file_rename(za, idx, name, ZIP_FL_ENC_GUESS);
            break;
        case 3: {
            /* undo operations */
            uint8_t which = u8(&st) % 3;
            if (which == 0) {
                zip_unchange(za, idx);
            }
            else if (which == 1) {
                zip_unchange_all(za);
            }
            else {
                zip_unchange_archive(za);
            }
            break;
        }
        case 4: {
            /* add a new entry */
            zip_source_t *fs = make_source(za, &st, 4096);
            if (fs == NULL) {
                break;
            }
            if (zip_file_add(za, name, fs, ZIP_FL_OVERWRITE | ZIP_FL_ENC_GUESS) < 0) {
                zip_source_free(fs);
            }
            break;
        }
        case 5: {
            /* extra fields: set, then delete by index/id, then count */
            zip_uint16_t ef_id = u16(&st);
            size_t ef_len;
            const uint8_t *ef = take(&st, u8(&st) % 200, &ef_len);
            zip_flags_t ef_flags = (u8(&st) & 1) ? ZIP_FL_LOCAL : ZIP_FL_CENTRAL;

            zip_file_extra_field_set(za, idx, ef_id, ZIP_EXTRA_FIELD_NEW, ef, (zip_uint16_t)ef_len, ZIP_FL_LOCAL);
            (void)zip_file_extra_fields_count(za, idx, ef_flags);
            (void)zip_file_extra_fields_count_by_id(za, idx, ef_id, ef_flags);
            if (u8(&st) & 1) {
                zip_file_extra_field_delete_by_id(za, idx, ef_id, (zip_uint16_t)(u8(&st) % 4), ef_flags);
            }
            else {
                zip_file_extra_field_delete(za, idx, (zip_uint16_t)(u16(&st) % 4), ef_flags);
            }
            break;
        }
        case 6: {
            /* external attributes */
            zip_uint8_t opsys = (zip_uint8_t)(u8(&st) % 3); /* DOS/UNIX/NTFS */
            zip_uint32_t attrib = u32(&st);
            zip_flags_t attr_flags = (u8(&st) & 1) ? ZIP_FL_LOCAL : ZIP_FL_CENTRAL;
            zip_file_set_external_attributes(za, idx, attr_flags, opsys, attrib);
            break;
        }
        case 7: {
            /* mtime */
            zip_int64_t mtime = (zip_int64_t)(zip_uint32_t)u32(&st);
            zip_file_set_mtime(za, idx, (time_t)mtime, (u8(&st) & 1) ? ZIP_FL_LOCAL : ZIP_FL_CENTRAL);
            break;
        }
        case 8: {
            /* file comment */
            size_t clen;
            const uint8_t *c = take(&st, u8(&st) % 200, &clen);
            zip_file_set_comment(za, idx, (const char *)c, (zip_uint16_t)clen, ZIP_FL_ENC_GUESS);
            break;
        }
        case 9: {
            /* archive comment */
            size_t clen;
            const uint8_t *c = take(&st, u8(&st) % 200, &clen);
            zip_set_archive_comment(za, (const char *)c, (zip_uint16_t)clen);
            break;
        }
        case 10: {
            /* compression method */
            static const zip_int32_t methods[7] = {ZIP_CM_STORE, ZIP_CM_DEFLATE, ZIP_CM_DEFAULT, ZIP_CM_BZIP2, ZIP_CM_XZ, ZIP_CM_LZMA, ZIP_CM_ZSTD};
            zip_set_file_compression(za, idx, methods[u8(&st) % 7], u8(&st) % 10);
            break;
        }
        default: {
            /* directory entry */
            zip_dir_add(za, name, ZIP_FL_ENC_GUESS);
            break;
        }
        }
    }

    /* Serialize: exercises the write path over the modified archive. */
    if (zip_close(za) < 0) {
        zip_discard(za);
        zip_source_free(src); /* release our keep reference */
        return 0;
    }

    /* Read the freshly written archive back.  The first zip_close()
       released the reference the first zip_open_from_source() took,
       so this is our last reference to src: hand it to this open.
       On success the archive owns it and releases it via
       zip_close()/zip_discard() below; on failure we still own it
       and free it here.  src is not used after this point. */
    zip_error_init(&error);
    za = zip_open_from_source(src, ZIP_RDONLY, &error);
    if (za == NULL) {
        zip_source_free(src); /* open failed: we still own src */
        zip_error_fini(&error);
        return 0;
    }
    zip_error_fini(&error);

    zip_set_default_password(za, PASSWORD);
    {
        zip_int64_t n = zip_get_num_entries(za, 0);
        zip_int64_t j;
        char rbuf[8192];
        for (j = 0; j < n; j++) {
            zip_file_t *f = zip_fopen_index(za, (zip_uint64_t)j, 0);
            if (f == NULL) {
                continue;
            }
            while (zip_fread(f, rbuf, sizeof(rbuf)) > 0) {
                ;
            }
            zip_fclose(f);
        }
    }

    if (zip_close(za) < 0) {
        zip_discard(za);
    }
    return 0;
}

#ifdef __cplusplus
}
#endif
