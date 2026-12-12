// A finite cut defers the first step, but the final bound must still try
// induction. States 0 and 5 alternate; their interval admits 2 and 3.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT: Solving inductive step k = 2
// EXPECT: Proved by k-induction at bound 2
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Solving inductive step k = 1
#include <limits.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  for (unsigned i = 0; i < 1000; ++i) {
    __VERIFIER_assume(INT_MAX + (x == 3) > 0);
    x = x == 0 ? 5 : x == 5 ? 0 : x == 2 ? 3 : 6;
  }
  return 0;
}
