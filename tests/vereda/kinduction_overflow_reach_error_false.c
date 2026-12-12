// Under no-overflow a returning reach_error is an ordinary function.
// Finite base unwinding must reach the overflow after the returning call.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Deferring inductive step while finite base unwinding remains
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
