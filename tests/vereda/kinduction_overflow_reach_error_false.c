// Under no-overflow a returning reach_error is an ordinary function.
// Its call must not cut off the later overflow or become a step hypothesis.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Solving inductive step
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) {}
int main(void) {
  int counter = INT_MAX - 4;
  while (__VERIFIER_nondet_int()) {
    reach_error();
    ++counter;
  }
  return 0;
}
