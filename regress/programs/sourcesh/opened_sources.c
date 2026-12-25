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

#include "sourcesh.h"

#include <stdlib.h>
#include <string.h>

struct opened_source_t {
    char *name;
    zip_source_t *source;
    zip_t *archive;
    struct opened_source_t *next;
};

typedef struct opened_source_t opened_source_t;

opened_source_t opened_sources = {NULL, NULL, NULL, NULL};

zip_source_t *find_opened_source(const char *name, error_message_t *error) {
    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->name && strcmp(p->name, name) == 0) {
            if (p->source == NULL) {
                error_message_set_format(error, "source named '%s' has been freed", name);
            }
            return p->source;
        }
    }

    error_message_set_format(error, "no source named '%s'", name);
    return NULL;
}

bool add_opened_source(const char *name, zip_source_t *source, error_message_t *error) {
    return add_opened_source_with_archive(name, source, NULL, error);
}

bool add_opened_source_with_archive(const char *name, zip_source_t *source, zip_t *archive, error_message_t *error) {
    opened_source_t *new_source;

    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->name && strcmp(p->name, name) == 0) {
            if (p->source == NULL) {
                p->source = source;
                p->archive = archive;
                return true;
            }
            error_message_set_format(error, "source named '%s' already exists", name);
            return false;
        }
    }

    if ((new_source = malloc(sizeof(opened_source_t))) == NULL) {
        error_message_set_format(error, "out of memory");
        return false;
    }
    new_source->name = strdup(name);
    if (!new_source->name) {
        free(new_source);
        error_message_set_format(error, "out of memory");
        return false;
    }
    new_source->source = source;
    new_source->archive = archive;
    new_source->next = opened_sources.next;
    opened_sources.next = new_source;
    return true;
}

bool discard_opened_source_archive(zip_source_t *source, error_message_t *error) {
    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->source == source) {
            if (p->archive == NULL) {
                error_message_set_format(error, "source has no archive");
                return false;
            }
            zip_discard(p->archive);
            p->archive = NULL;
            return true;
        }
    }
    error_message_set_format(error, "no such source");
    return false;
}

bool free_opened_source(zip_source_t *source, error_message_t *error) {
    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->source == source) {
            zip_source_free(p->source);
            p->source = NULL;
            if (p->archive != NULL) {
                zip_discard(p->archive);
                p->archive = NULL;
            }
            return true;
        }
    }
    error_message_set_format(error, "no such source");
    return false;
}

void free_all_opened_sources() {
    opened_source_t *p = opened_sources.next;
    while (p != NULL) {
        opened_source_t *next = p->next;
        if (p->source) {
            zip_source_free(p->source);
        }
        if (p->archive != NULL) {
            zip_discard(p->archive);
        }
        free(p->name);
        free(p);
        p = next;
    }
    opened_sources.next = NULL;
}

bool is_source_opened(const char *name) {
    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->name && strcmp(p->name, name) == 0) {
            return p->source != NULL;
        }
    }
    return false;
}

bool convert_source(const argument_type_t *type, argument_t *argument, const char *value, error_message_t *error) {
    zip_source_t *source = find_opened_source(value, error);
    if (!source) {
        return false;
    }
    argument->pointer = source;
    return true;
}

void complete_source(completions_t *completions, const argument_type_t *type, const char *str) {
    size_t str_len = strlen(str);
    for (opened_source_t *p = opened_sources.next; p != NULL; p = p->next) {
        if (p->name && (str == NULL || strncmp(p->name, str, str_len) == 0)) {
            completions_add(completions, p->name);
        }
    }
}

/* clang-format off */
argument_type_t source_argument_type_instance = {
    "source", convert_source, complete_source, NULL, {.pointer = NULL}
};
/* clang-format on */
