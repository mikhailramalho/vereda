// The first step is inconclusive; finite base progress defers the second.
// The final bound must still try induction. States 0 and 5 alternate.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: Solving inductive step k = 3
// EXPECT: Proved by k-induction at bound 3
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Solving inductive step k = 2
#include <limits.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  for (unsigned i = 0; i < 1000 && __VERIFIER_nondet_uint(); ++i) {
    __VERIFIER_assume(INT_MAX + (x == 3) > 0);
    x = x == 0 ? 5 : x == 5 ? 0 : x == 2 ? 3 : 6;
  }
  return 0;
}
