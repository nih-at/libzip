#include "zip.h"

zip_source_t *source_fail_create(zip_source_t *lower, zip_int64_t fail_commands, zip_error_t *error);
zip_source_t *source_hole(zip_t *zs, const char *fname, int flags);
zip_source_t *source_hole_create(const char *fname, int flags, zip_error_t *error);
zip_source_t *source_nul(zip_t *zs, zip_uint64_t length);
zip_source_t *source_nul_create(zip_uint64_t length, zip_error_t *error);

