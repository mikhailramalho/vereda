// Overflow can return the largest finite value in a directed rounding mode.
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <errno.h>
#include <float.h>
#include <fenv.h>
#pragma STDC FENV_ACCESS ON

_Noreturn void reach_error(void) { abort(); }
int main(void) {
  if (fesetround(FE_DOWNWARD))
    abort();
  errno = 0;
  double v = strtod("1e9999", 0);
  if (v == DBL_MAX && errno == ERANGE)
    reach_error();
  return 0;
}
