#ifndef HAD_DIRECTORY_H
#define HAD_DIRECTORY_H

#include <time.h>

struct directory_entry {
    char *full_name;  /* the full path name of the entry, including the directory path */
    char *name;       /* the name of the entry, without the directory path */
    time_t mtime;     /* the modification time of the entry */
    size_t size;      /* the size of the entry */
    int is_directory; /* whether the entry is a directory */
};

typedef struct directory_entry directory_entry_t;
typedef struct directory directory_t;

/**
 * Initialize a directory entry object.
 * @param entry The directory entry object to initialize.
 */
void directory_entry_init(directory_entry_t *entry);

/**
 * Set the values of a directory entry object.
 * @param entry The directory entry object to set.
 * @param directory_name The name of the directory containing the entry.
 * @param entry_name The name of the entry.
 * @param size The size of the entry.
 * @param mtime The modification time of the entry.
 * @param is_directory Whether the entry is a directory.
 * @param contains_directory_name Whether `entry_name` contains the directory name as a prefix.
 * @return 0 on success, -1 on error.
 */
int directory_entry_set(directory_entry_t *entry, const char *directory_name, const char *entry_name, size_t size, time_t mtime, int is_directory, int contains_directory_name);

/**
 * Finalize a directory entry object.
 * @param entry The directory entry object to finalize.
 */
void directory_entry_fini(directory_entry_t *entry);

/**
 * Create a new directory object for the specified path.
 * @param path The path to the directory.
 * @param need_mtime Whether to store modification times for entries.
 * @return A pointer to the new directory object, or NULL on error.
 */
directory_t *directory_new(const char *path, int need_mtime);

/**
 * Free the directory object.
 * @param dir The directory object to free.
 */
void directory_free(directory_t *dir);

/**
 * Open the directory for reading.
 * @param dir The directory object.
 * @return 0 on success, -1 on error.
 */
int directory_open(directory_t *dir);

/**
 * Close the directory.
 * @param dir The directory object.
 * @return 0 on success, -1 on error.
 */
int directory_close(directory_t *dir);

/**
 * Read the next entry in the directory.
 *
 * The returned entry is valid until the next call to `directory_next_entry` or `directory_close` on `dir`.
 *
 * @param dir The directory object.
 * @return A pointer to the next directory entry, or `NULL` on error or end of directory.
 */
const directory_entry_t *directory_next_entry(directory_t *dir);

/**
 * Check if an error occured. Use this to distinguish between end of directory and error when `directory_next_entry` returns `NULL`.
 * @param dir The directory object.
 * @return 1 if the directory is OK, 0 otherwise.
 */
int directory_ok(directory_t *dir);

/**
 * Get the error message for the last operation on the directory.
 * @param dir The directory object.
 * @return The error message string.
 */
const char *directory_error_message(directory_t *dir);

#endif /* HAD_DIRECTORY_H */
