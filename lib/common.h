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

/* This include file contains definitions used internally by libzip and also by programs in src and regress. */

#ifndef HAD_COMMON_H
#define HAD_COMMON_H

#define UNSIGNED_ADD_FITS(a, b) ((a) + (b) >= (a))
#define UNSIGNED_ADD_THREE_FITS(a, b, c) (UNSIGNED_ADD_FITS((a), (b)) && UNSIGNED_ADD_FITS((a) + (b), (c)))
#define UNSIGNED_ADD_FITS_CAPPED(a, b, cap) ((b) <= (cap) && (a) <= (cap) - (b))
#define UNSIGNED_SUBTRACT_FITS(a, b) ((a) >= (b))
#define UNSIGNED_MULTIPLY_FITS_CAPPED(a, b, cap) ((b) == 0 || (cap) / (b) >= (a))

#define UNSIGNED_PLUS_SIGNED_FITS(a, b) ((b) >= 0 ? UNSIGNED_ADD_FITS((a), (b)) : (a) + (b) < (a))
#define UNSIGNED_PLUS_SIGNED_FITS_CAPPED(a, b, cap) ((b) >= 0 ? UNSIGNED_ADD_FITS_CAPPED((a), (b), (cap)) : ((a) + (b) < (a) && (a) + (b) <= (cap)))

#define ASSIGN_UNSIGNED_ADD_FITS(r, a, b) (UNSIGNED_ADD_FITS((a), (b)) ? (r) = (a) + (b), 1 : 0)
#define ASSIGN_UNSIGNED_ADD_THREE_FITS(r, a, b, c) (UNSIGNED_ADD_THREE_FITS((a), (b), (c)) ? (r) = (a) + (b) + (c), 1 : 0)
#define ASSIGN_UNSIGNED_ADD_FITS_CAPPED(r, a, b, cap) (UNSIGNED_ADD_FITS_CAPPED((a), (b), (cap)) ? (r) = (a) + (b), 1 : 0)
#define ASSIGN_UNSIGNED_SUBTRACT_FITS(r, a, b) (UNSIGNED_SUBTRACT_FITS((a), (b)) ? (r) = (a) - (b), 1 : 0)
#define ASSIGN_UNSIGNED_MULTIPLY_FITS_CAPPED(r, a, b, cap) (UNSIGNED_MULTIPLY_FITS_CAPPED((a), (b), (cap)) ? (r) = (a) * (b), 1 : 0)

#define ASSIGN_UNSIGNED_PLUS_SIGNED_FITS(r, a, b) (UNSIGNED_PLUS_SIGNED_FITS((a), (b)) ? (r) = (a) + (b), 1 : 0)
#define ASSIGN_UNSIGNED_PLUS_SIGNED_FITS_CAPPED(r, a, b, cap) (UNSIGNED_PLUS_SIGNED_FITS_CAPPED((a), (b), (cap)) ? (r) = (a) + (b), 1 : 0)

#define ZIP_MAX(a, b) ((a) > (b) ? (a) : (b))
#define ZIP_MIN(a, b) ((a) < (b) ? (a) : (b))


#endif /* HAD_COMMON_H */