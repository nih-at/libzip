#include "compat.h"

#include <string.h>

int zip_memcpy_s(void *dest, size_t destsz, const void *src, size_t count) {
    if (dest == NULL) {
        return 1;
    }
    if (src == NULL || count > destsz) {
        memset(dest, 0, destsz);
        return 1;
    }
    memcpy(dest, src, count);
    return 0;
}
