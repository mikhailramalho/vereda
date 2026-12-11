// glibc can report underflow even when rounding up to the smallest normal.
// RUN: -m64 --unwind 64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --unwind 64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <errno.h>
#include <float.h>

_Noreturn void reach_error(void) { abort(); }
int main(void) {
  errno = 0;
  double v = strtod("2.2250738585072012e-308", 0);
  if (v == DBL_MIN && errno == ERANGE)
    reach_error();
  return 0;
}
