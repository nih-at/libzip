#ifndef REGRESS_CMOCKA_INCLUDES_H
#define REGRESS_CMOCKA_INCLUDES_H

/* cmocka 1.1.x references jmp_buf/va_list without including <setjmp.h>/<stdarg.h>
   (fixed upstream in 2.0); include the standard headers cmocka relies on first.
   cmocka.h also defines a macro `run_test` that collides with test programs that
   use `run_test` as a function name (crypto_clear.c); undef it, since these
   programs only use the cmocka_unit_test group runner. */
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#undef run_test

/* regress/programs/cmocka_utilities.c uses cmocka_print_error(), which the
   2.x upstream cmocka provides and the 1.1.x distribution header does not. */
#ifndef cmocka_print_error
#define cmocka_print_error cm_print_error
#endif

#endif /* REGRESS_CMOCKA_INCLUDES_H */
