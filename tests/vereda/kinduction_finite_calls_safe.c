// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 100002 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 100002 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION FAILED
// A finite SCEV bound must not skip the first step for repeated entries.
// Each call keeps symbolic state through a large constant-trip loop.
#include <stdlib.h>
void reach_error(void) { exit(1); }
extern unsigned __VERIFIER_nondet_uint(void);

static void check(unsigned tag) {
  unsigned x = 0;
  for (unsigned i = 0; i < 100000; ++i) {
    if (__VERIFIER_nondet_uint())
      x = tag - x;
    if (i == 2 && x > 1)
      reach_error();
  }
}
static void wrapper(unsigned tag) { check(tag); }

int main(void) {
  wrapper(1);
  wrapper(1);
  wrapper(1);
  return 0;
}
