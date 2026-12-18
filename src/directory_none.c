#include "directory.h"

directory_t *directory_new(const char *path, int need_mtime) {
    return NULL;
}

void directory_free(directory_t *dir) {
}

int directory_ok(directory_t *dir) {
    return 0;
}

int directory_open(directory_t *dir) {
    return -1;
}

int directory_close(directory_t *dir) {
    return -1;
}

const directory_entry_t *directory_next_entry(directory_t *dir) {
    return NULL;
}

const char *directory_error_message(directory_t *dir) {
    return "directory listing not supported";
}
