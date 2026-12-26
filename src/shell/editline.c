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

#include "shell_int.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>

#include <histedit.h>

#include "escape.h"

bool use_readline(const char *script_filename) {
    return script_filename == NULL && isatty(fileno(stdin));
}

static const char *prompt_func(EditLine *el) {
    return shell_get_prompt();
}

/* TODO: use completions directly instead of converting to matches */
static unsigned char complete_wrapper(EditLine *el, int ch) {
    const LineInfo *line_info = el_line(el);
    size_t position = line_info->cursor - line_info->buffer;
    size_t last_word_length;
    char open_quote = '\0';
    completions_t *completions = complete(line_info->buffer, position, &last_word_length, &open_quote);
    /* complete() returns NULL if the line cannot be parsed, e.g. for an
       unknown command or a trailing escape character */
    char **matches = completions_get_matches(completions);
    char *prefix;
    size_t prefix_length, i, full_match;

    if (matches == NULL || matches[0] == NULL) {
        completions_free(completions);
        free_completions(matches);
        return CC_ERROR;
    }

    prefix = matches[0];
    prefix_length = strlen(prefix);
    full_match = 1;

    for (i = 0; matches[i] != NULL; i++) {
        size_t match_length = 0;
        for (match_length = 0; matches[i][match_length] != '\0' && match_length < prefix_length; match_length++) {
            if (matches[i][match_length] != prefix[match_length]) {
                break;
            }
        }
        if (match_length < prefix_length) {
            prefix_length = match_length;
            full_match = 0;
        }
    }

    if (prefix_length > last_word_length) {
        char s[3];
        char *p = prefix + last_word_length;
        while (p < prefix + last_word_length + prefix_length) {
            if (*p == '\\' || *p == (open_quote ? open_quote : ' ')) {
                s[0] = '\\';
                s[1] = *p;
                s[2] = '\0';
            }
            else {
                s[0] = *p;
                s[1] = '\0';
            }
            el_insertstr(el, s);
            p++;
        }
        if (full_match && matches[1] == NULL) {
            if (open_quote != '\0') {
                s[0] = open_quote;
                s[1] = '\0';
                el_insertstr(el, s);
            }
            el_insertstr(el, " ");
        }
        completions_free(completions);
        free_completions(matches);
        return CC_REFRESH;
    }

    /* TODO: sort matches, display them in a user-friendly way, limit number of matches displayed */
    printf("\n");
    for (i = 0; matches[i] != NULL; i++) {
        char *escaped_match = escape_control_characters(matches[i], strlen(matches[i]), NULL);
        printf("%s\n", escaped_match != NULL ? escaped_match : "(out of memory)");
        free(escaped_match);
    }
    completions_free(completions);
    free_completions(matches);
    return CC_REDISPLAY;
}

bool execute_lines_readline() {
    int line_len;
    EditLine *el;
    History *hist;
    HistEvent ev;
    command_status_t status;
    error_message_t error_message = ERROR_MESSAGE_INIT;

    if ((el = el_init("zipsh", stdin, stdout, stderr)) == NULL) {
        return false;
    }
    if ((hist = history_init()) == NULL) {
        el_end(el);
        return false;
    }

    history(hist, &ev, H_SETSIZE, 100);
    el_set(el, EL_HIST, history, hist);
    el_set(el, EL_PROMPT, prompt_func);
    el_set(el, EL_EDITOR, "emacs");
    el_set(el, EL_SIGNAL, 1);
    el_source(el, NULL);
    el_set(el, EL_ADDFN, "complete", "completion function", complete_wrapper);
    el_set(el, EL_BIND, "\t", "complete", NULL);

    while (true) {
        const char *line = el_gets(el, &line_len);
        if (line == NULL) {
            break;
        }
        history(hist, &ev, H_ENTER, line);

        status = execute_line(line, &error_message);
        if (status == COMMAND_STATUS_ERROR) {
            fprintf(stderr, "%s\n", error_message_get(&error_message));
        }
        else if (status == COMMAND_STATUS_EXIT) {
            break;
        }
    }

    error_message_fini(&error_message);
    history_end(hist);
    el_end(el);
    return true;
}
