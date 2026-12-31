/* Test the public modification time API and Extended Timestamp extra field. */
#include "zip.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define UT 0x5455
#define CHECK(test)                                            \
    do {                                                       \
        if (!(test)) {                                         \
            fprintf(stderr, "line %d: %s\n", __LINE__, #test); \
            exit(1);                                           \
        }                                                      \
    } while (0)

static zip_t *open_archive(const char *path, int flags) {
    int error;
    zip_t *za = zip_open(path, flags, &error);
    CHECK(za != NULL);
    return za;
}

static void check_mtime(zip_t *za, zip_uint64_t index, zip_flags_t flags, time_t expected) {
    zip_stat_t st;
    CHECK(zip_stat_index(za, index, flags, &st) == 0);
    CHECK((st.valid & ZIP_STAT_MTIME) != 0);
    if (st.mtime != expected) {
        fprintf(stderr, "mtime: got %lld, expected %lld\n", (long long)st.mtime, (long long)expected);
        exit(1);
    }
}

static void add_file(zip_t *za, const char *name) {
    zip_source_t *source = zip_source_buffer(za, "x", 1, 0);
    CHECK(source != NULL);
    CHECK(zip_file_add(za, name, source, 0) >= 0);
}

static void check_field(zip_t *za, zip_uint64_t index, zip_flags_t flags, const unsigned char *expected, zip_uint16_t length) {
    zip_uint16_t actual_length;
    const zip_uint8_t *data = zip_file_extra_field_get_by_id(za, index, UT, 0, &actual_length, flags);
    CHECK(data != NULL);
    CHECK(actual_length == length);
    CHECK(memcmp(data, expected, length) == 0);
}

static time_t dos_2000(void) {
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = 100;
    tm.tm_mday = 1;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

struct timed_source {
    time_t early, late;
    int read;
    int finished;
};

static zip_int64_t timed_source_callback(void *userdata, void *data, zip_uint64_t len, zip_source_cmd_t cmd) {
    struct timed_source *source = userdata;
    switch (cmd) {
    case ZIP_SOURCE_SUPPORTS:
        return zip_source_make_command_bitmap(ZIP_SOURCE_OPEN, ZIP_SOURCE_READ, ZIP_SOURCE_CLOSE, ZIP_SOURCE_STAT, ZIP_SOURCE_ERROR, ZIP_SOURCE_FREE, -1);
    case ZIP_SOURCE_OPEN:
        source->read = 0;
        return 0;
    case ZIP_SOURCE_READ:
        if (source->read || len == 0) {
            return 0;
        }
        *(char *)data = 'x';
        source->read = 1;
        source->finished = 1;
        return 1;
    case ZIP_SOURCE_STAT: {
        zip_stat_t *st = data;
        if (len < sizeof(*st)) {
            return -1;
        }
        zip_stat_init(st);
        st->size = 1;
        st->mtime = source->finished ? source->late : source->early;
        st->valid = ZIP_STAT_SIZE | ZIP_STAT_MTIME;
        return sizeof(*st);
    }
    case ZIP_SOURCE_CLOSE:
    case ZIP_SOURCE_FREE:
        return 0;
    default:
        return -1;
    }
}

int main(int argc, char **argv) {
    /* This is 2023-11-14 at 22:13:21 UTC, not a local clock value. */
    const time_t odd = (time_t)1700000001;
    const time_t even = (time_t)1700000002;
    const unsigned char first[] = {7, 1, 0xf1, 0x53, 0x65};
    const unsigned char changed[] = {7, 2, 0xf1, 0x53, 0x65};
    const unsigned char local[] = {7, 1, 0xf1, 0x53, 0x65, 3, 2, 1, 0, 4, 5, 6, 7};
    const unsigned char changed_local[] = {7, 2, 0xf1, 0x53, 0x65, 3, 2, 1, 0, 4, 5, 6, 7};
    const unsigned char local_cleared[] = {6, 3, 2, 1, 0, 4, 5, 6, 7};
    const unsigned char malformed[] = {1, 0, 0};
    const unsigned char no_mtime[] = {0, 1, 0xf1, 0x53, 0x65};
    const unsigned char just_odd[] = {1, 1, 0xf1, 0x53, 0x65};
    zip_t *za;
    zip_source_t *zs;
    zip_file_t *zf;
    struct timed_source late_source = {1700000000, 1700000001, 0, 0};
    struct timed_source initial_source = {1700000001, 1700000001, 0, 0};
    char readback;
    zip_uint8_t *large_field;

    CHECK(argc == 2);
    za = open_archive(argv[1], ZIP_CREATE | ZIP_TRUNCATE);
    add_file(za, "existing");
    CHECK(zip_file_set_dostime(za, 0, 0, (20 << 9) | (1 << 5) | 1, 0) == 0);
    CHECK(zip_file_extra_field_set(za, 0, UT, ZIP_EXTRA_FIELD_NEW, local, sizeof(local), ZIP_FL_LOCAL) == 0);
    CHECK(zip_file_extra_field_set(za, 0, UT, ZIP_EXTRA_FIELD_NEW, first, sizeof(first), ZIP_FL_CENTRAL) == 0);
    add_file(za, "plain");
    CHECK(zip_file_set_dostime(za, 1, 0, (20 << 9) | (1 << 5) | 1, 0) == 0);
    CHECK(zip_close(za) == 0);

    za = open_archive(argv[1], 0);
    check_mtime(za, 0, 0, odd);
    CHECK(zip_file_extra_field_set(za, 0, UT, 0, changed, sizeof(changed), ZIP_FL_CENTRAL) == 0);
    check_mtime(za, 0, 0, even);
    check_mtime(za, 0, ZIP_FL_UNCHANGED, odd);
    CHECK(zip_file_extra_field_set(za, 0, UT, 0, malformed, sizeof(malformed), ZIP_FL_CENTRAL) == 0);
    check_mtime(za, 0, 0, dos_2000());
    CHECK(zip_unchange(za, 0) == 0);
    check_mtime(za, 0, 0, odd);
    CHECK(zip_file_set_mtime(za, 0, even, 0) == 0);
    check_mtime(za, 0, 0, even);
    check_field(za, 0, ZIP_FL_LOCAL, changed_local, sizeof(changed_local));
    check_field(za, 0, ZIP_FL_CENTRAL, changed, sizeof(changed));
    CHECK(zip_file_set_mtime(za, 1, odd, 0) == 0);
    check_field(za, 1, ZIP_FL_CENTRAL, just_odd, sizeof(just_odd));
    zs = zip_source_buffer(za, "y", 1, 0);
    CHECK(zs != NULL);
    CHECK(zip_file_replace(za, 1, zs, 0) == 0);
    check_mtime(za, 1, 0, odd);
    CHECK(zip_close(za) == 0);

    za = open_archive(argv[1], 0);
    check_mtime(za, 0, 0, even);
    check_mtime(za, 1, 0, odd);
    CHECK(zip_file_set_dostime(za, 0, 0, (20 << 9) | (1 << 5) | 1, 0) == 0);
    check_mtime(za, 0, 0, dos_2000());
    check_field(za, 0, ZIP_FL_LOCAL, local_cleared, sizeof(local_cleared));
    CHECK(zip_file_extra_field_set(za, 0, UT, 0, no_mtime, sizeof(no_mtime), ZIP_FL_CENTRAL) == 0);
    check_mtime(za, 0, 0, dos_2000());
    CHECK(zip_file_extra_field_delete_by_id(za, 1, UT, ZIP_EXTRA_FIELD_ALL, ZIP_FL_CENTRAL) == 0);
    check_mtime(za, 1, 0, (time_t)1700000000);
    check_mtime(za, 1, ZIP_FL_UNCHANGED, odd);

    zs = zip_source_function(za, timed_source_callback, &late_source);
    CHECK(zs != NULL);
    CHECK(zip_file_add(za, "late", zs, 0) == 2);
    zs = zip_source_function(za, timed_source_callback, &initial_source);
    CHECK(zs != NULL);
    CHECK(zip_file_add(za, "initial", zs, 0) == 3);
    CHECK(zip_close(za) == 0);
    za = open_archive(argv[1], ZIP_RDONLY);
    check_mtime(za, 0, 0, dos_2000());
    check_mtime(za, 2, 0, odd);
    check_mtime(za, 3, 0, odd);
    check_field(za, 2, ZIP_FL_CENTRAL, just_odd, sizeof(just_odd));
    check_field(za, 3, ZIP_FL_LOCAL, just_odd, sizeof(just_odd));
    zf = zip_fopen_index(za, 2, 0);
    CHECK(zf != NULL);
    CHECK(zip_fread(zf, &readback, 1) == 1 && readback == 'x');
    CHECK(zip_fclose(zf) == 0);
    zip_discard(za);

    /* The same absolute seconds must be recovered after reopening, even
       when DOS cannot represent the date. */
    za = open_archive(argv[1], 0);
    if ((time_t)-1 < 0) {
        CHECK(zip_file_set_mtime(za, 3, (time_t)-1, 0) == 0);
    }
    CHECK(zip_file_set_mtime(za, 2, (time_t)2147483647, 0) == 0);
    CHECK(zip_close(za) == 0);
    za = open_archive(argv[1], ZIP_RDONLY);
    if ((time_t)-1 < 0) {
        check_mtime(za, 3, 0, (time_t)-1);
    }
    check_mtime(za, 2, 0, (time_t)2147483647);
    zip_discard(za);
    CHECK(remove(argv[1]) == 0);

    /* A failed central field insertion must not leave a local UT behind. */
    za = open_archive(argv[1], ZIP_CREATE | ZIP_TRUNCATE);
    add_file(za, "full");
    CHECK(zip_file_set_mtime(za, 0, (time_t)1700000000, 0) == 0);
    large_field = calloc(65531, 1);
    CHECK(large_field != NULL);
    CHECK(zip_file_extra_field_set(za, 0, 0xcafe, ZIP_EXTRA_FIELD_NEW, large_field, 65531, ZIP_FL_CENTRAL) == 0);
    free(large_field);
    CHECK(zip_file_set_mtime(za, 0, odd, 0) < 0);
    check_mtime(za, 0, 0, (time_t)1700000000);
    CHECK(zip_file_extra_fields_count_by_id(za, 0, UT, ZIP_FL_LOCAL) == 0);
    zip_discard(za);
    puts("extended timestamp checks passed");
    return 0;
}
