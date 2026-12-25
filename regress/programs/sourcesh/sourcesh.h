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

#ifndef HAD_SOURCESH_H
#define HAD_SOURCESH_H

#include "shell.h"
#include "shell_util.h"

zip_source_t *find_opened_source(const char *name, error_message_t *error);
bool is_source_opened(const char *name);
bool add_opened_source(const char *name, zip_source_t *source, error_message_t *error);
bool add_opened_source_with_archive(const char *name, zip_source_t *source, zip_t *archive, error_message_t *error);
bool discard_opened_source_archive(zip_source_t *source, error_message_t *error);
bool free_opened_source(zip_source_t *source, error_message_t *error);
void free_all_opened_sources();

extern argument_type_t source_argument_type_instance;
#define argument_type_source &source_argument_type_instance

#define ARGUMENT_SOURCE 0

#define SOURCE_ARGUMENTS \
    { "source", "source to use", argument_type_source, ARGUMENT_REQUIRED, {.pointer = NULL } }

#define CREATE_SOURCE_ARGUMENTS \
    { "source", "source to use", argument_type_string, ARGUMENT_REQUIRED, {.string = NULL } }

extern const argument_type_t argument_type_seek_whence_instance;
#define argument_type_seek_whence &argument_type_seek_whence_instance

extern const argument_type_t argument_type_source_command_instance;
#define argument_type_source_command &argument_type_source_command_instance

#endif /* HAD_SOURCESH_H */
