/*
 zip_file_set_mtime.c -- set modification time of entry.
 Copyright (C) 2014-2024 Dieter Baron and Thomas Klausner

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

#include "zipint.h"
#include <string.h>

/* Rewrite only the mtime of a UT field; preserve the local atime and
   creation time. The central directory contains only mtime. */
static bool update_mtime_field(zip_extra_field_t **head, const time_t *mtime, bool create, bool local, zip_uint8_t *local_flags, zip_error_t *error) {
    zip_extra_field_t *old = _zip_ef_find(*head, ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL);
    zip_uint8_t data[13];
    zip_buffer_t *buffer;
    zip_uint8_t flags = local ? 0 : *local_flags;
    zip_uint32_t atime = 0, ctime = 0;
    zip_uint16_t length;
    zip_extra_field_t *updated;

    if (old == NULL && (!create || mtime == NULL)) {
        return true;
    }

    if (old && old->size) {
        if ((buffer = _zip_buffer_new(old->data, old->size)) == NULL) {
            zip_error_set(error, ZIP_ER_MEMORY, 0);
            return false;
        }
        flags = _zip_buffer_get_8(buffer) & 7;
        if (flags & 1) {
            (void)_zip_buffer_get_32(buffer);
        }
        if (local) {
            if ((flags & 2) && _zip_buffer_left(buffer) >= 4) {
                atime = _zip_buffer_get_32(buffer);
            }
            else {
                flags &= (zip_uint8_t)~2;
            }
            if ((flags & 4) && _zip_buffer_left(buffer) >= 4) {
                ctime = _zip_buffer_get_32(buffer);
            }
            else {
                flags &= (zip_uint8_t)~4;
            }
            *local_flags = flags & 6;
        }
        _zip_buffer_free(buffer);
    }

    if (mtime != NULL) {
        flags |= 1;
    }
    else {
        flags &= (zip_uint8_t)~1;
    }
    if ((buffer = _zip_buffer_new(data, sizeof(data))) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return false;
    }
    _zip_buffer_put_8(buffer, flags);
    if (mtime != NULL) {
        _zip_buffer_put_32(buffer, (zip_uint32_t)*mtime);
    }
    if (local && (flags & 2)) {
        _zip_buffer_put_32(buffer, atime);
    }
    if (local && (flags & 4)) {
        _zip_buffer_put_32(buffer, ctime);
    }
    length = (zip_uint16_t)_zip_buffer_offset(buffer);
    _zip_buffer_free(buffer);

    if (old && old->size == length && memcmp(old->data, data, length) == 0) {
        return true;
    }

    if ((updated = _zip_ef_set(*head, ZIP_EF_EXTENDED_TIMESTAMP, old ? 0 : ZIP_EXTRA_FIELD_NEW, data, length, error)) == NULL) {
        return false;
    }
    *head = updated;
    return true;
}


/* Stage both lists before changing either. On error the original dirent
   and its timestamps are unchanged. A late source stat can add the field
   to the central directory only, where no data has been written yet. */
bool zip_dirent_update_mtime_fields(zip_dirent_t *de, const time_t *mtime, bool local, zip_error_t *error) {
    zip_extra_fields_t fields = de->extra_fields;
    zip_uint8_t local_flags = 0;
    bool create;

    if (mtime != NULL && ((zip_int64_t)*mtime < ZIP_INT32_MIN || (zip_int64_t)*mtime > ZIP_INT32_MAX)) {
        mtime = NULL;
    }

    create = mtime != NULL && _zip_d2u_time(&de->last_mod) != *mtime;
    if (!create && _zip_ef_find(fields.central, ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL) == NULL && (!local || _zip_ef_find(fields.local, ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL) == NULL)) {
        return true;
    }
    if (!_zip_extra_fields_clone(&fields, error)) {
        _zip_extra_fields_fini(&fields);
        return false;
    }
    if ((local && !update_mtime_field(&fields.local, mtime, create, true, &local_flags, error)) || !update_mtime_field(&fields.central, mtime, create, false, &local_flags, error)) {
        _zip_extra_fields_fini(&fields);
        return false;
    }

    if (!de->cloned || (de->changed & ZIP_DIRENT_EXTRA_FIELD)) {
        _zip_extra_fields_fini(&de->extra_fields);
    }
    de->extra_fields = fields;
    de->changed |= ZIP_DIRENT_EXTRA_FIELD;
    return true;
}


static int zip_file_set_time(zip_t *za, zip_uint64_t idx, zip_uint16_t dtime, zip_uint16_t ddate, zip_flags_t flags, time_t *mtime) {
    zip_entry_t *e;
    zip_dostime_t old_dostime;

    if (_zip_get_dirent(za, idx, 0, NULL) == NULL) {
        return -1;
    }

    if (ZIP_IS_RDONLY(za)) {
        zip_error_set(&za->error, ZIP_ER_RDONLY, 0);
        return -1;
    }
    if (ZIP_WANT_TORRENTZIP(za)) {
        zip_error_set(&za->error, ZIP_ER_NOT_ALLOWED, 0);
        return -1;
    }

    e = za->entry + idx;

    if (e->orig != NULL && e->orig->encryption_method == ZIP_EM_TRAD_PKWARE && !ZIP_ENTRY_CHANGED(e, ZIP_DIRENT_ENCRYPTION_METHOD) && !ZIP_ENTRY_DATA_CHANGED(e)) {
        zip_error_set(&za->error, ZIP_ER_OPNOTSUPP, 0);
        return -1;
    }

    if (_zip_read_local_ef(za, idx) < 0) {
        return -1;
    }

    if (e->changes == NULL) {
        if ((e->changes = _zip_dirent_clone(e->orig)) == NULL) {
            zip_error_set(&za->error, ZIP_ER_MEMORY, 0);
            return -1;
        }
    }

    old_dostime = e->changes->last_mod;
    e->changes->last_mod.time = dtime;
    e->changes->last_mod.date = ddate;
    if (!zip_dirent_update_mtime_fields(e->changes, mtime, true, &za->error)) {
        e->changes->last_mod = old_dostime;
        return -1;
    }
    if (mtime != NULL) {
        e->changes->last_mod_mtime = *mtime;
        e->changes->last_mod_mtime_valid = true;
    }
    else {
        e->changes->last_mod_mtime_valid = false;
    }
    e->changes->changed |= ZIP_DIRENT_LAST_MOD;

    return 0;
}

ZIP_EXTERN int zip_file_set_dostime(zip_t *za, zip_uint64_t idx, zip_uint16_t dtime, zip_uint16_t ddate, zip_flags_t flags) {
    return zip_file_set_time(za, idx, dtime, ddate, flags, NULL);
}


ZIP_EXTERN int zip_file_set_mtime(zip_t *za, zip_uint64_t idx, time_t mtime, zip_flags_t flags) {
    zip_dostime_t dostime;

    if (_zip_u2d_time(mtime, &dostime, &za->error) < 0) {
        return -1;
    }

    return zip_file_set_time(za, idx, dostime.time, dostime.date, flags, &mtime);
}
