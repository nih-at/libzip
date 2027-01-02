#include "compat/src_compat.h"

/* This code is public domain -- Will Hartung 4/9/09 */
#include <stdio.h>
#include <stdlib.h>

#include "compat/src_compat.h"

zip_int64_t getline(char **lineptr, size_t *n, FILE *stream) {
    char *bufptr;
    size_t size;
    size_t length;
    int c;

    if (lineptr == NULL) {
        return -1;
    }
    if (stream == NULL) {
        return -1;
    }
    if (n == NULL) {
        return -1;
    }
    bufptr = *lineptr;
    size = bufptr == NULL ? 0 : *n;

    c = fgetc(stream);
    if (c == EOF) {
        return -1;
    }

    length = 0;
    while (c != EOF) {
        /* Keep one byte for the terminating NUL. */
        if (length + 1 >= size) {
            char *new_bufptr = (char *)realloc(bufptr, size + 128);
            if (new_bufptr == NULL) {
                /* Hand back what we have so the caller can free it. */
                *lineptr = bufptr;
                *n = size;
                return -1;
            }
            bufptr = new_bufptr;
            size += 128;
        }
        bufptr[length++] = (char)c;
        if (c == '\n') {
            break;
        }
        c = fgetc(stream);
    }

    bufptr[length] = '\0';
    *lineptr = bufptr;
    *n = size;

    return (zip_int64_t)length;
}
