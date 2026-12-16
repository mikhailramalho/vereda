// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m32
// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m64
// EXPECT: Paused finite round at bound
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A late check needs the second half of a single straight-line helper.
// Every volatile increment must execute once across instruction pauses.
#include "finite_slice.h"
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 4; ++i) {
    if (x * x == 2)
      reach_error();
    if (i == 3 && x != 7)
      expensive();
  }
  if (scratch != (x == 7 ? 0 : 2048))
    reach_error();
  return 0;
}
