/*
  zip_write_encrypt_fuzzer.c -- write encrypted data to an archive file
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
    One harness now covers the file-based write path with all four
    encryption methods for every input:

      - ZIP_EM_AES_128
      - ZIP_EM_AES_192
      - ZIP_EM_AES_256
      - ZIP_EM_TRAD_PKWARE

    The archive is written to a real file (zip_open() with
    ZIP_CREATE), which the in-memory round-trip fuzzer does not do.
*/

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zip.h>

#ifdef __cplusplus
extern "C" {
#endif

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *path = "test_encrypt.zip";
    const char *password = "password";
    const char *file = "filename";
    /* Run every method for every input: seed and corpus inputs often
       share fixed leading bytes, so picking the method from the input
       would systematically skip methods for whole classes of inputs. */
    static const zip_uint16_t methods[4] = {ZIP_EM_AES_128, ZIP_EM_AES_192, ZIP_EM_AES_256, ZIP_EM_TRAD_PKWARE};
    size_t m;

    for (m = 0; m < 4; m++) {
        int error = 0;
        struct zip *archive;
        struct zip_source *source;
        int index;

        (void)remove(path);
        if ((archive = zip_open(path, ZIP_CREATE, &error)) == NULL) {
            return 0;
        }

        source = zip_source_buffer(archive, data, size, 0);
        if (source == NULL) {
            zip_discard(archive);
            return 0;
        }

        index = (int)zip_file_add(archive, file, source, ZIP_FL_OVERWRITE);
        if (index < 0) {
            zip_source_free(source);
            zip_discard(archive);
            return 0;
        }
        if (zip_file_set_encryption(archive, index, methods[m], password) < 0) {
            zip_discard(archive);
            return 0;
        }
        if (zip_close(archive) < 0) {
            zip_discard(archive);
            return 0;
        }
        (void)remove(path);
    }

    return 0;
}

#ifdef __cplusplus
}
#endif
