// Each assertion is wrong for some values only: lround is 3 on [2.5, 3.5),
// lrint and lround differ at ties with an odd integer below them, lrint
// gives LONG_MIN for a NaN and past LONG_MAX, and rounding upwards takes
// (0, 0.5) to 1.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 4 checked, 0 passed, 4 failed
#include <fenv.h>
#include <limits.h>
extern long lrint(double);
extern long lround(double);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assert(lrint(x) != LONG_MIN || x < -9e18);
  double y = __VERIFIER_nondet_double();
  __VERIFIER_assume(y > -10 && y < 10);
  __VERIFIER_assert(lround(y) != 3);
  __VERIFIER_assert(lrint(y) == lround(y));
  double z = __VERIFIER_nondet_double();
  __VERIFIER_assume(z > 0 && z < 0.5);
  fesetround(FE_UPWARD);
  __VERIFIER_assert(lrint(z) == 0);
  return 0;
}
