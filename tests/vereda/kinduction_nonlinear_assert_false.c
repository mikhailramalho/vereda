// As kinduction_nonlinear_assert_safe, but the sum after the loop overflows
// once the loop has run twice. Prioritizing finite base unwinding must still
// report a reachable overflow at the next bound (#1349).
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <limits.h>
extern short __VERIFIER_nondet_short(void);
extern void __VERIFIER_assume(int);
int main(void) {
  short k = __VERIFIER_nondet_short();
  __VERIFIER_assume(k >= 0 && k <= 20);
  long long x = 0, y = 0, c = 0;
  while (1) {
    __VERIFIER_assume(6 * x - 2 * y * y * y - 3 * y * y - y == 0);
    if (!(c < k))
      break;
    c = c + 1;
    y = y + 1;
    x = y * y + x;
  }
  return (int)y + (INT_MAX - 1);
}
