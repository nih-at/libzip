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

#include "shell.h"

#include "compat/src_compat.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static shell_prompt_function_t current_prompt_function = NULL;
static char *current_prompt = NULL;

const char *shell_get_prompt(void) {
    if (current_prompt_function) {
        return current_prompt_function();
    }
    else if (current_prompt) {
        return current_prompt;
    }
    return "> ";
}

void shell_set_prompt_function(shell_prompt_function_t prompt_function) {
    current_prompt_function = prompt_function;
}

void shell_set_prompt(const char *format, ...) {
    va_list args;
    char *previous_prompt = current_prompt;
    va_start(args, format);
    if (vasprintf(&current_prompt, format, args) == -1) {
        current_prompt = previous_prompt;
    }
    else {
        free(previous_prompt);
    }
    va_end(args);
}
