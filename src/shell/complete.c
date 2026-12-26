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

#include "common.h"
#include "compat/src_compat.h"
#include "shell_int.h"

#include <stdlib.h>
#include <string.h>

words_t *completion_words = NULL;

completions_t *completions_new(const char *prefix, size_t prefix_length) {
    completions_t *completions = malloc(sizeof(completions_t));
    if (!completions) {
        return NULL;
    }

    if (prefix != NULL && prefix_length != 0) {
        if (prefix_length == SIZE_MAX) {
            completions->prefix = strdup(prefix);
        }
        else {
            completions->prefix = (char *)malloc(prefix_length + 1);
            if (completions->prefix != NULL) {
                memcpy(completions->prefix, prefix, prefix_length);
                completions->prefix[prefix_length] = '\0';
            }
        }
        if (completions->prefix == NULL) {
            free(completions);
            return NULL;
        }
    }
    else {
        completions->prefix = NULL;
    }
    completions->matches = NULL;
    completions->n_matches = 0;
    completions->matches_capacity = 0;
    return completions;
}

void completions_free(completions_t *completions) {
    if (!completions) {
        return;
    }
    free(completions->prefix);
    for (size_t i = 0; i < completions->n_matches; i++) {
        free(completions->matches[i]);
    }
    free(completions->matches);
    free(completions);
}

bool completions_add(completions_t *completions, const char *match) {
    if (completions->n_matches == completions->matches_capacity) {
        size_t new_capacity = completions->matches_capacity == 0 ? 4 : completions->matches_capacity * 2;
        char **new_matches = realloc(completions->matches, new_capacity * sizeof(char *));
        if (!new_matches) {
            return false;
        }
        completions->matches = new_matches;
        completions->matches_capacity = new_capacity;
    }
    completions->matches[completions->n_matches] = strdup(match);
    if (!completions->matches[completions->n_matches]) {
        return false;
    }
    completions->n_matches++;
    return true;
}

char **completions_get_matches(const completions_t *completions) {
    size_t alloc_size;
    char **matches = NULL;

    if (completions == NULL || completions->n_matches == 0) {
        return NULL;
    }
    if (!UNSIGNED_ADD_FITS(completions->n_matches, 1) || !ASSIGN_UNSIGNED_MULTIPLY_FITS_CAPPED(alloc_size, completions->n_matches + 1, sizeof(char *), SIZE_MAX)) {
        return NULL;
    }
    if ((matches = (char **)malloc(alloc_size)) == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < completions->n_matches; i++) {
        if (completions->prefix) {
            if (asprintf(matches + i, "%s%s", completions->prefix, completions->matches[i]) < 0) {
                matches[i] = NULL;
            }
        }
        else {
            matches[i] = strdup(completions->matches[i]);
        }
        if (!matches[i]) {
            for (size_t j = 0; j < i; j++) {
                free(matches[j]);
            }
            free(matches);
            return NULL;
        }
    }
    matches[completions->n_matches] = NULL;
    return matches;
}

static int compare_strings(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

const char *completions_get_insertion(char **matches, size_t last_word_length, size_t *insertion_length) {
    const char *prefix;
    size_t prefix_length;
    size_t i;

    if (matches == NULL || matches[0] == NULL) {
        return NULL;
    }

    prefix = matches[0];
    prefix_length = strlen(prefix);

    for (i = 0; matches[i] != NULL; i++) {
        size_t match_length;
        for (match_length = 0; match_length < prefix_length && matches[i][match_length] != '\0'; match_length++) {
            if (matches[i][match_length] != prefix[match_length]) {
                break;
            }
        }
        if (match_length < prefix_length) {
            prefix_length = match_length;
        }
    }

    if (prefix_length <= last_word_length) {
        return NULL;
    }

    *insertion_length = prefix_length - last_word_length;
    return prefix + last_word_length;
}

void completions_sort(completions_t *completions) {
    if (completions->n_matches < 2) {
        return;
    }
    qsort(completions->matches, completions->n_matches, sizeof(char *), compare_strings);
}


completions_t *complete(const char *line, size_t position, size_t *last_word_length, char *open_quote) {
    completions_t *completions = NULL;
    error_message_t error_message = ERROR_MESSAGE_INIT;

    if (completion_words == NULL) {
        completion_words = words_new();
    }
    words_clear(completion_words);
    if (!words_parse_partial(completion_words, line, line + position, &error_message)) {
        error_message_fini(&error_message);
        return NULL;
    }

    if (last_word_length) {
        if (completion_words->n_words == 0) {
            *last_word_length = 0;
        }
        else {
            *last_word_length = strlen(completion_words->words[completion_words->n_words - 1]);
        }
    }
    if (open_quote) {
        *open_quote = completion_words->open_quote;
    }

    if (completion_words->n_words < 2) {
        const char *word = completion_words->n_words > 0 ? completion_words->words[0] : "";
        completions = completions_new(NULL, 0);
        complete_command(completions, argument_type_string, word);
    }
    else {
        const command_t *cmd;
        invocation_t *invocation = NULL;

        if ((cmd = find_command(completion_words->words[0])) == NULL) {
            return NULL;
        }

        invocation = invocation_new(cmd, NULL, completion_words->n_words, completion_words->words, &error_message, &completions);

        error_message_fini(&error_message);
        invocation_free(invocation);
    }
    return completions;
}

void free_completions(char **matches) {
    size_t i;

    if (matches == NULL) {
        return;
    }
    for (i = 0; matches[i] != NULL; i++) {
        free(matches[i]);
    }
    free(matches);
}
