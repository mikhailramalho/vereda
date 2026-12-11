// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Overflow is reached in the callee on the fifth iteration, in the base case.
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
static int step(int x) { return x + 1; }
int main(void) {
  int value = INT_MAX - 4;
  while (__VERIFIER_nondet_int()) {
    value = step(value);
  }
  return 0;
}
