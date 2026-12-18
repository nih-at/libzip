#include "compat/src_compat.h"

#include "directory.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void directory_entry_init(directory_entry_t *entry) {
    entry->full_name = NULL;
    entry->name = NULL;
    entry->mtime = 0;
    entry->size = 0;
    entry->is_directory = 0;
}

void directory_entry_fini(directory_entry_t *entry) {
    free(entry->full_name);
    entry->full_name = NULL;
    entry->name = NULL;
}

int directory_entry_set(directory_entry_t *entry, const char *directory_name, const char *entry_name, size_t size, time_t mtime, int is_directory, int contains_directory_name) {
    size_t directory_name_length = strlen(directory_name);
    size_t entry_name_length = strlen(entry_name);
    int is_root = directory_name_length == 1 && directory_name[0] == '/';

    directory_entry_fini(entry);
    if (contains_directory_name) {
        if (entry_name_length < directory_name_length || strncmp(entry_name, directory_name, directory_name_length) != 0 || (!is_root && entry_name[directory_name_length] != '/' && entry_name[directory_name_length] != '\0')) {
            errno = EINVAL;
            return -1;
        }
        if (is_directory && entry_name[entry_name_length - 1] != '/') {
            if (asprintf(&entry->full_name, "%s/", entry_name) < 0) {
                entry->full_name = NULL;
                errno = ENOMEM;
            }
        }
        else {
            entry->full_name = strdup(entry_name);
        }
    }
    else {
        if (asprintf(&entry->full_name, "%s%s%s%s", directory_name, (directory_name[0] == '\0' && entry_name[0] == '\0') ? "" : "/", entry_name, is_directory ? "/" : "") < 0) {
            entry->full_name = NULL;
            errno = ENOMEM;
        }
    }
    if (entry->full_name == NULL) {
        return -1;
    }
    entry->name = entry->full_name + directory_name_length + (is_root ? 0 : 1);

    entry->mtime = mtime;
    entry->size = is_directory ? 0 : size;
    entry->is_directory = is_directory;
    return 0;
}
