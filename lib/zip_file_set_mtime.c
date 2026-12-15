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

#include <stdlib.h>
#include <string.h>

#include "zipint.h"


static bool prepare_extended_mtime(zip_extra_field_t *head, const zip_extra_field_t *old, const time_t *mtime, zip_uint8_t flags, zip_extra_field_t **replacement, zip_error_t *error) {
    bool had_mtime = old && old->size > 0 && (old->data[0] & 1);
    zip_uint16_t old_prefix = had_mtime ? 5 : 1;
    zip_uint16_t prefix = mtime ? 5 : 1;
    zip_uint16_t tail_length = 0;
    zip_int32_t total;
    zip_extra_field_t *field;

    *replacement = NULL;
    if (mtime == NULL && !had_mtime) {
        return true;
    }

    if (old && old->size >= old_prefix) {
        flags = old->data[0];
        tail_length = old->size - old_prefix;
    }
    total = _zip_ef_size(head);
    if (total < 0 || total - (old ? old->size + 4 : 0) + prefix + tail_length + 4 > ZIP_UINT16_MAX) {
        zip_error_set(error, ZIP_ER_EF_TOO_LARGE, 0);
        return false;
    }

    if ((field = _zip_ef_new(ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL)) == NULL) {
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return false;
    }
    field->size = prefix + tail_length;
    if ((field->data = (zip_uint8_t *)malloc(field->size)) == NULL) {
        _zip_ef_free(field);
        zip_error_set(error, ZIP_ER_MEMORY, 0);
        return false;
    }

    if (mtime != NULL) {
        zip_uint32_t seconds = (zip_uint32_t)*mtime;
        field->data[0] = flags | 1;
        field->data[1] = (zip_uint8_t)seconds;
        field->data[2] = (zip_uint8_t)(seconds >> 8);
        field->data[3] = (zip_uint8_t)(seconds >> 16);
        field->data[4] = (zip_uint8_t)(seconds >> 24);
    }
    else {
        field->data[0] = flags & (zip_uint8_t)~1u;
    }
    if (tail_length > 0) {
        memcpy(field->data + prefix, old->data + old_prefix, tail_length);
    }
    *replacement = field;
    return true;
}


static void replace_extended_mtime(zip_extra_field_t **head, zip_extra_field_t *replacement) {
    zip_extra_field_t *previous = NULL;
    zip_extra_field_t *old;

    if (replacement == NULL) {
        return;
    }
    old = _zip_ef_find(*head, ZIP_EF_EXTENDED_TIMESTAMP, 0, &previous);
    if (old != NULL) {
        replacement->next = old->next;
        old->next = NULL;
        _zip_ef_free(old);
    }
    if (previous != NULL) {
        previous->next = replacement;
    }
    else {
        *head = replacement;
    }
}


static bool update_extended_mtime(zip_t *za, zip_uint64_t idx, const time_t *mtime, bool needs_extended) {
    zip_dirent_t *de = za->entry[idx].changes;
    zip_extra_field_t *local = _zip_ef_find(de->extra_fields.local, ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL);
    zip_extra_field_t *central = _zip_ef_find(de->extra_fields.central, ZIP_EF_EXTENDED_TIMESTAMP, 0, NULL);
    zip_extra_field_t *new_local;
    zip_extra_field_t *new_central;
    zip_uint8_t local_flags;

    if (!needs_extended && local == NULL && central == NULL) {
        return true;
    }

    /* Prepare both headers before changing either one. */
    if (!prepare_extended_mtime(de->extra_fields.local, local, mtime, 0, &new_local, &za->error)) {
        return false;
    }
    if (new_local != NULL) {
        local = new_local;
    }
    local_flags = local && local->size > 0 ? (local->data[0] & 6) : 0;
    if (!prepare_extended_mtime(de->extra_fields.central, central, mtime, local_flags, &new_central, &za->error)) {
        _zip_ef_free(new_local);
        return false;
    }
    if (new_local == NULL && new_central == NULL) {
        return true;
    }
    if (_zip_file_extra_field_prepare_for_change(za, idx) < 0) {
        _zip_ef_free(new_local);
        _zip_ef_free(new_central);
        return false;
    }
    replace_extended_mtime(&de->extra_fields.local, new_local);
    replace_extended_mtime(&de->extra_fields.central, new_central);
    zip_dirent_update_extended_mtime(de);
    return true;
}


static int zip_file_set_time(zip_t *za, zip_uint64_t idx, const zip_dostime_t *dostime, const time_t *mtime, bool extended_fits) {
    zip_entry_t *e;
    bool needs_extended;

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

    needs_extended = extended_fits && _zip_d2u_time(dostime) != *mtime;
    if (!update_extended_mtime(za, idx, extended_fits ? mtime : NULL, needs_extended)) {
        return -1;
    }

    e->changes->last_mod = *dostime;
    if (!e->changes->last_mod_mtime_from_extra_field) {
        e->changes->last_mod_mtime_valid = mtime != NULL;
        if (mtime != NULL) {
            e->changes->last_mod_mtime = *mtime;
        }
    }
    e->changes->changed |= ZIP_DIRENT_LAST_MOD;

    return 0;
}


ZIP_EXTERN int zip_file_set_dostime(zip_t *za, zip_uint64_t idx, zip_uint16_t dtime, zip_uint16_t ddate, zip_flags_t flags) {
    zip_dostime_t dostime = {dtime, ddate};

    return zip_file_set_time(za, idx, &dostime, NULL, false);
}


ZIP_EXTERN int zip_file_set_mtime(zip_t *za, zip_uint64_t idx, time_t mtime, zip_flags_t flags) {
    zip_dostime_t dostime;
    bool extended_fits = mtime >= ZIP_INT32_MIN && mtime <= ZIP_INT32_MAX;

    if (extended_fits && mtime < 0) {
        /* Pre-epoch times use the earliest DOS date. Some platforms' localtime
           also rejects negative time_t values. */
        dostime.date = (1 << 5) + 1;
        dostime.time = 0;
    }
    else if (_zip_u2d_time(mtime, &dostime, &za->error) < 0) {
        return -1;
    }

    return zip_file_set_time(za, idx, &dostime, &mtime, extended_fits);
}
