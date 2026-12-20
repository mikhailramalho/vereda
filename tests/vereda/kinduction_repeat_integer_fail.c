// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Inductive step k = 1 inconclusive
// Only the second input fails, after the first bound.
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
  wrapper(n, tag);
  wrapper(n, tag);
}

int main(void) {
  pair(2, 1);
  pair(100, 4);
}
