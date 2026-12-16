// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m32
// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m64
// EXPECT: Paused finite round at bound 3
// EXPECT-NOT: Paused finite round at bound 3[\s\S]*Resuming main
// EXPECT: ^VERIFICATION FAILED$
// The other path reaches its check without returning from expensive().
#include "finite_slice.h"
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 4; ++i) {
    if (x * x == 2)
      reach_error();
    if (i == 3 && x == 7)
      expensive();
    if (i == 3 && x == 8)
      reach_error();
  }
  return 0;
}
