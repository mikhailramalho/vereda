// RUN: -m32 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// EXPECT: FAILED +\[main\.assertion\.1\]
// EXPECT: ^VERIFICATION FAILED$
// A range on an input can fail before any products are needed.
#include "solver_chains.h"

int main(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned y = __VERIFIER_nondet_uint();
    if (y > 4 && y < 7)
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
