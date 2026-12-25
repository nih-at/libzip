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
#include <string.h>

#include "shell.h"


const command_t *find_command(const char *name) {
    size_t i;

    for (i = 0; i < n_commands; i++) {
        if (strcmp(name, commands[i]->name) == 0) {
            return commands[i];
        }
    }

    return NULL;
}


bool execute_command(const command_t *cmd, int argc, char **argv, error_message_t *error_message) {
    bool ok = true;
    invocation_t *invocation = invocation_new(cmd, NULL, argc, argv, error_message, NULL);

    if (invocation == NULL) {
        return false;
    }

    ok = cmd->function(invocation, error_message);
    invocation_free(invocation);
    return ok;
}


void complete_command(completions_t *completions, const argument_type_t *type, const char *str) {
    for (size_t i = 0; i < n_commands; i++) {
        if (strncmp(commands[i]->name, str, strlen(str)) == 0) {
            completions_add(completions, commands[i]->name);
        }
    }
}


const option_definition_t *command_find_short_option(const command_t *cmd, char short_name) {
    for (size_t i = 0; i < cmd->n_options; i++) {
        if (cmd->options[i].id == short_name) {
            return &cmd->options[i];
        }
    }
    return NULL;
}

const option_definition_t *command_find_long_option(const command_t *cmd, const char *long_name, size_t long_name_length) {
    if (long_name_length == 0) {
        return NULL;
    }

    for (size_t i = 0; i < cmd->n_options; i++) {
        if (cmd->options[i].long_name == NULL) {
            continue;
        }
        if (long_name_length == SIZE_MAX) {
            if (strcmp(cmd->options[i].long_name, long_name) == 0) {
                return &cmd->options[i];
            }
        }
        else if (strlen(cmd->options[i].long_name) == long_name_length && strncmp(cmd->options[i].long_name, long_name, long_name_length) == 0) {
            return &cmd->options[i];
        }
    }
    return NULL;
}
