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

#include <stdlib.h>

#include "shell.h"

words_t *words_new(void) {
    words_t *words = (words_t *)malloc(sizeof(words_t));
    if (!words) {
        return NULL;
    }
    words->words = NULL;
    words->words_capacity = 0;

    words->text = NULL;
    words->text_capacity = 0;

    words_clear(words);

    return words;
}

void words_clear(words_t *words) {
    if (!words) {
        return;
    }
    words->next_word_start = 0;
    words->next_char = 0;
    words->n_words = 0;
}

void words_free(words_t *words) {
    if (!words) {
        return;
    }
    free(words->text);
    free(words->words);
    free(words);
}


bool words_add_char(words_t *words, char c, error_message_t *error_message) {
    if (words->next_char + 1 >= words->text_capacity) {
        size_t new_capacity = words->text_capacity == 0 ? 64 : words->text_capacity * 2;
        char *new_text = (char *)realloc(words->text, new_capacity);
        if (!new_text) {
            error_message_set(error_message, "out of memory");
            return false;
        }
        for (size_t i = 0; i < words->n_words; i++) {
            words->words[i] = new_text + (words->words[i] - words->text);
        }
        words->text = new_text;
        words->text_capacity = new_capacity;
    }
    words->text[words->next_char++] = c;
    return true;
}

bool words_add_word(words_t *words, bool add_empty, error_message_t *error_message) {
    if (!add_empty && words->next_word_start == words->next_char) {
        return true;
    }

    if (!words_add_char(words, '\0', error_message)) {
        return false;
    }
    if (words->n_words + 1 >= words->words_capacity) {
        size_t new_capacity = words->words_capacity == 0 ? 8 : words->words_capacity * 2;
        char **new_words = (char **)realloc(words->words, new_capacity * sizeof(char *));
        if (!new_words) {
            error_message_set(error_message, "out of memory");
            return false;
        }
        words->words = new_words;
        words->words_capacity = new_capacity;
    }
    words->words[words->n_words++] = words->text + words->next_word_start;
    words->next_word_start = words->next_char;
    return true;
}

bool words_parse(words_t *words, const char *line, error_message_t *error_message) {
    return words_parse_partial(words, line, NULL, error_message);
}

bool words_parse_partial(words_t *words, const char *line, const char *end, error_message_t *error_message) {
    const char *p = line;
    char quote = '\0';
    bool add_empty = false;

    words_clear(words);

    while ((end == NULL || p < end) && *p) {
        switch (*p) {
        case ' ':
        case '\t':
        case '\r':
        case '\n':
            if (quote == '\0') {
                if (!words_add_word(words, add_empty, error_message)) {
                    return false;
                }
                add_empty = false;
            }
            else {
                if (!words_add_char(words, *p, error_message)) {
                    return false;
                }
            }
            break;

        case '\'':
        case '"':
            if (quote == '\0') {
                quote = *p;
                add_empty = true;
            }
            else if (quote == *p) {
                quote = '\0';
            }
            else {
                if (!words_add_char(words, *p, error_message)) {
                    return false;
                }
            }
            break;

        case '\\': {
            char c;
            p++;
            if ((end != NULL && p >= end) || *p == '\0') {
                error_message_set(error_message, "unexpected end of line after escape character");
                return false;
            }
            switch (*p) {
            case 'n':
                c = '\n';
                break;
            case 'r':
                c = '\r';
                break;
            case 't':
                c = '\t';
                break;
            case '\\':
            case '"':
            case '\'':
                c = *p;
                break;
            default:
                error_message_set_format(error_message, "unknown escape sequence \\%c", *p);
                return false;
            }
            if (!words_add_char(words, c, error_message)) {
                return false;
            }
            break;
        }
        default:
            if (!words_add_char(words, *p, error_message)) {
                return false;
            }
        }
        p++;
    }

    if (end == NULL) {
        if (quote != '\0') {
            if (error_message) {
                error_message_set_format(error_message, "unmatched quote %c", quote);
            }
            return false;
        }
    }
    else {
        /* For partial parsing, unclosed quotes are okay. */
        /* But we want to know if the last word was complete. */
        words->open_quote = quote;
        add_empty = true;
    }

    return words_add_word(words, add_empty, error_message);
}
