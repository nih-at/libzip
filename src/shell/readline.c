#include "shell_int.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>

#include <readline/history.h>
#include <readline/readline.h>

static char **complete_wrapper(const char *text, int start, int end) {
    completions_t *completions = complete(text, start, NULL, NULL);
    char **matches = completions_get_matches(completions);

    completions_free(completions);
    if (matches == NULL) {
        matches = (char **)malloc(sizeof(char *));
        matches[0] = NULL;
    }
    return matches;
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
