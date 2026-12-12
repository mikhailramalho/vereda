// The first bound is safe; the fifth increment overflows.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int counter = INT_MAX - 4;
  while (__VERIFIER_nondet_int())
    ++counter;
  return 0;
}
