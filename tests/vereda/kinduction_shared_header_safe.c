// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// Each call to pair reaches both calls to the same wrapper. Only the last
// invocation can fail in the unsafe twin, after the first base bound.
extern unsigned __VERIFIER_nondet_uint(void);
#include <stdlib.h>
void reach_error(void) { exit(1); }

static void check(unsigned n, unsigned tag) {
  for (unsigned i = 0; i < n && __VERIFIER_nondet_uint(); ++i)
    if (i == 3 && tag == 4)
      reach_error();
}

static void wrapper(unsigned n, unsigned tag) { check(n, tag); }
static void pair(unsigned n, unsigned tag) {
  wrapper(1, 0);
  wrapper(n, tag);
}

int main(void) {
  pair(2, 1);
  pair(100, 3);
  return 0;
}
