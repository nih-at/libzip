/* This include file contains definitions used internally by libzip and also by programs in src and regress. */

#ifndef HAD_COMMON_H
#define HAD_COMMON_H

#include "zipconf.h"

#define ZIP_MAX(a, b) ((a) > (b) ? (a) : (b))
#define ZIP_MIN(a, b) ((a) < (b) ? (a) : (b))

#define UNSIGNED_ADD_FITS(a, b) ((a) + (b) >= (a))
#define UNSIGNED_ADD_THREE_FITS(a, b, c) (UNSIGNED_ADD_FITS((a), (b)) && UNSIGNED_ADD_FITS((a) + (b), (c)))
#define UNSIGNED_ADD_FITS_CAPPED(a, b, cap) ((b) <= (cap) && (a) <= (cap) - (b))
#define UNSIGNED_SUBTRACT_FITS(a, b) ((a) >= (b))
#define UNSIGNED_MULTIPLY_FITS_CAPPED(a, b, cap) ((b) == 0 || (cap) / (b) >= (a))

/* Evaluate in zip_uint64_t so narrower unsigned operands are not promoted to a wider signed type.
   Per ANSI C89 3.2.1.2 / ISO C99 6.3.1.3p2, converting signed b < 0 to zip_uint64_t reduces modulo 2^64,
   so (zip_uint64_t)0 - (zip_uint64_t)(b) yields |b| without signed overflow even at ZIP_INT64_MIN.
   a and r must have 8-, 16-, 32-, or 64-bit unsigned integer types; cap must be unsigned or a non-negative constant; b is signed. */
#define UNSIGNED_TYPE_MAX(x) ((sizeof(x) == 1 ? (zip_uint64_t)ZIP_UINT8_MAX : (sizeof(x) == 2 ? (zip_uint64_t)ZIP_UINT16_MAX : (sizeof(x) == 4 ? (zip_uint64_t)ZIP_UINT32_MAX : ZIP_UINT64_MAX))))
#define UNSIGNED_NEGATIVE_MAGNITUDE(b) ((zip_uint64_t)0 - (zip_uint64_t)(b))

#define UNSIGNED_PLUS_SIGNED_FITS(a, b) UNSIGNED_PLUS_SIGNED_FITS_CAPPED((a), (b), UNSIGNED_TYPE_MAX(a))
#define UNSIGNED_PLUS_SIGNED_FITS_CAPPED(a, b, cap) ((b) >= 0 ? UNSIGNED_ADD_FITS_CAPPED((zip_uint64_t)(a), (zip_uint64_t)(b), (zip_uint64_t)(cap)) : ((zip_uint64_t)(a) >= UNSIGNED_NEGATIVE_MAGNITUDE(b) && (zip_uint64_t)(a) - UNSIGNED_NEGATIVE_MAGNITUDE(b) <= (zip_uint64_t)(cap)))

#define ASSIGN_UNSIGNED_ADD_FITS(r, a, b) (UNSIGNED_ADD_FITS((a), (b)) ? (r) = (a) + (b), 1 : 0)
#define ASSIGN_UNSIGNED_ADD_THREE_FITS(r, a, b, c) (UNSIGNED_ADD_THREE_FITS((a), (b), (c)) ? (r) = (a) + (b) + (c), 1 : 0)
#define ASSIGN_UNSIGNED_ADD_FITS_CAPPED(r, a, b, cap) (UNSIGNED_ADD_FITS_CAPPED((a), (b), (cap)) ? (r) = (a) + (b), 1 : 0)
#define ASSIGN_UNSIGNED_SUBTRACT_FITS(r, a, b) (UNSIGNED_SUBTRACT_FITS((a), (b)) ? (r) = (a) - (b), 1 : 0)
#define ASSIGN_UNSIGNED_MULTIPLY_FITS_CAPPED(r, a, b, cap) (UNSIGNED_MULTIPLY_FITS_CAPPED((a), (b), (cap)) ? (r) = (a) * (b), 1 : 0)

#define ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r, a, b) (UNSIGNED_PLUS_SIGNED_FITS_CAPPED((a), (b), UNSIGNED_TYPE_MAX(r)) ? (r) = (zip_uint64_t)(a) + (zip_uint64_t)(b), 1 : 0)
#define ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r, a, b, cap) (UNSIGNED_PLUS_SIGNED_FITS_CAPPED((a), (b), ZIP_MIN((zip_uint64_t)(cap), UNSIGNED_TYPE_MAX(r))) ? (r) = (zip_uint64_t)(a) + (zip_uint64_t)(b), 1 : 0)

#endif /* HAD_COMMON_H */
