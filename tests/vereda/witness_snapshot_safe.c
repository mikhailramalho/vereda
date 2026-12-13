// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m32 --k-induction-parallel --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction-parallel --max-k-step 5 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: type: loop_invariant
// EXPECT: value: .*long long\)n\).*long long\)origin\)
// Two immutable names for the argument, and a header declaration
// for the global whose preheader load starts the second recurrence.
#include "witness_origin.h"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static void run(unsigned n) {
  unsigned copy = n;
  unsigned i = n, j = origin;
  while (i < 300) {
    ++i;
    j += 2;
  }
  if (j - origin != 2 * (i - copy))
    reach_error();
}
unsigned origin;
int main(void) {
  origin = __VERIFIER_nondet_uint();
  run(__VERIFIER_nondet_uint());
}
