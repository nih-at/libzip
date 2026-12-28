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

#include "shell_util.h"

/* clang-format off */
static argument_type_enum_entry_t compression_method_entries[] = {
    {"default", {.u16 = ZIP_CM_DEFAULT } },
    {"store", {.u16 = ZIP_CM_STORE } },
    {"deflate", {.u16 = ZIP_CM_DEFLATE } },
#if defined(HAVE_LIBBZ2)
    {"bzip2", {.u16 = ZIP_CM_BZIP2 } },
#endif
#if defined(HAVE_LIBLZMA)
    /*  Disabled - because 7z isn't able to unpack ZIP+LZMA ZIP+LZMA2
        archives made this way - and vice versa.

        {"lzma2", ZIP_CM_LZMA2},
    */
    {"lzma", { .u16 = ZIP_CM_LZMA } },
    {"xz", {.u16 = ZIP_CM_XZ } },
#endif
#if defined(HAVE_LIBZSTD)
    {"zstd", {.u16 = ZIP_CM_ZSTD } },
#endif
    {NULL, {0}}
};

static argument_type_enum_entry_t encryption_method_entries[] = {
    {"none", {.u16 = ZIP_EM_NONE } },
    {"PKWARE", {.u16 = ZIP_EM_TRAD_PKWARE } },
    {"AES-128", {.u16 = ZIP_EM_AES_128 } },
    {"AES-192", {.u16 = ZIP_EM_AES_192 } },
    {"AES-256", {.u16 = ZIP_EM_AES_256 } },
    {NULL, {0}}
};

// guess, utf-8, CP437, raw
static argument_type_enum_entry_t encoding_entries[] = {
    {"guess", {.u32 = 0 } },
    {"UTF-8", {.u32 = ZIP_FL_ENC_UTF_8 } },
    {"utf8", {.u32 = ZIP_FL_ENC_UTF_8 } },
    {"CP437", {.u32 = ZIP_FL_ENC_CP437 } },
    {"raw", {.u32 = ZIP_FL_ENC_RAW } },
    {NULL, {0}}
};

/* clang-format on */

const argument_type_t argument_type_compression_method_instance = ARGUMENT_TYPE_ENUM("compression_method", compression_method_entries);
const argument_type_t argument_type_encryption_method_instance = ARGUMENT_TYPE_ENUM("encryption_method", encryption_method_entries);
const argument_type_t argument_type_encoding_instance = ARGUMENT_TYPE_ENUM("encoding", encoding_entries);
