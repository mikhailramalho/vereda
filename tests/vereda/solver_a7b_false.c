// RUN: -m32 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// EXPECT: FAILED +\[main\.assertion\.1\]
// EXPECT: ^VERIFICATION FAILED$
// The first branch needs a guarded symbolic array read.
#include "solver_chains.h"

int g[8] = {0, 0, 0, 1, 0, 0, 0, 0};
int main(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned y = __VERIFIER_nondet_uint();
    if (y < 8 && g[y] == 1)
      reach_error();
  } else {
    CHECK_CHAIN(12345)
    CHECK_CHAIN(777)
    CHECK_CHAIN(4242)
  }
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
