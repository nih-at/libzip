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

#include <stdlib.h>
#include <string.h>

#include "escape.h"

void print_stat(const zip_stat_t *stat) {
    if (stat->valid & ZIP_STAT_NAME) {
        char *escaped_name = escape_control_characters(stat->name, strlen(stat->name), NULL);
        printf("Name: %s\n", escaped_name != NULL ? escaped_name : "(out of memory)");
        free(escaped_name);
    }
    if (stat->valid & ZIP_STAT_INDEX) {
        printf("Index: %" PRIu64 "\n", stat->index);
    }
    if (stat->valid & ZIP_STAT_SIZE) {
        printf("Size: %" PRIu64 "\n", stat->size);
    }
    if (stat->valid & ZIP_STAT_COMP_SIZE) {
        printf("Compressed Size: %" PRIu64 "\n", stat->comp_size);
    }
    if (stat->valid & ZIP_STAT_MTIME) {
        printf("Modification Time: %s\n", format_mtime(stat->mtime));
    }
    if (stat->valid & ZIP_STAT_CRC) {
        printf("CRC: %08x\n", (unsigned int)stat->crc);
    }
    if (stat->valid & ZIP_STAT_COMP_METHOD) {
        printf("Compression Method: %s\n", enum_argument_to_string(argument_type_compression_method, (argument_t){.u64 = stat->comp_method}, true));
    }
    if (stat->valid & ZIP_STAT_ENCRYPTION_METHOD) {
        printf("Encryption Method: %s\n", enum_argument_to_string(argument_type_encryption_method, (argument_t){.u64 = stat->encryption_method}, true));
    }
}