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

#include <readline/history.h>
#include <readline/readline.h>

static char **complete_wrapper(const char *text, int start, int end) {
    (void)text;
    (void)start;
    (void)end;

    completions_t *completions = complete(rl_line_buffer, (size_t)rl_point, NULL, NULL);
    char **matches = completions_get_matches(completions);
    size_t n_matches = 0;

    completions_free(completions);
    if (matches == NULL) {
        rl_attempted_completion_over = 1;
        return NULL;
    }

    while (matches[n_matches] != NULL) {
        n_matches++;
    }
    if (n_matches == 1) {
        return matches;
    }

    /* readline expects the first entry to be the common prefix of the matches. */
    size_t prefix_length = strlen(matches[0]);
    for (size_t i = 1; i < n_matches; i++) {
        size_t j = 0;
        while (j < prefix_length && matches[i][j] != '\0' && matches[i][j] == matches[0][j]) {
            j++;
        }
        if (j < prefix_length) {
            prefix_length = j;
        }
    }

    char **readline_matches = (char **)malloc((n_matches + 2) * sizeof(char *));
    if (readline_matches == NULL) {
        free_completions(matches);
        rl_attempted_completion_over = 1;
        return NULL;
    }
    if ((readline_matches[0] = (char *)malloc(prefix_length + 1)) == NULL) {
        free(readline_matches);
        free_completions(matches);
        rl_attempted_completion_over = 1;
        return NULL;
    }
    memcpy(readline_matches[0], matches[0], prefix_length);
    readline_matches[0][prefix_length] = '\0';
    for (size_t i = 0; i < n_matches; i++) {
        readline_matches[i + 1] = matches[i];
    }
    readline_matches[n_matches + 1] = NULL;
    free(matches);
    return readline_matches;
}

bool use_readline(const char *script_filename) {
    return script_filename == NULL && isatty(fileno(stdin));
}


bool execute_lines_readline() {
    rl_attempted_completion_function = complete_wrapper;
    command_status_t status;
    error_message_t error_message = ERROR_MESSAGE_INIT;

    while (true) {
        char *prompt;
        char *line = NULL;
        asprintf(&prompt, "%s ", shell_get_prompt());
        line = readline(prompt);
        free(prompt);
        if (line == NULL) {
            break;
        }
        if (*line != '\0') {
            add_history(line);
            status = execute_line(line, &error_message);
            if (status == COMMAND_STATUS_ERROR) {
                fprintf(stderr, "%s\n", error_message_get(&error_message));
            }
            else if (status == COMMAND_STATUS_EXIT) {
                free(line);
                break;
            }
        }
        free(line);
    }
    error_message_fini(&error_message);
    return true;
}
