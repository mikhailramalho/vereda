// Each assertion fails: the first four hold only for the values a plausible
// mistake in modf would give (a fraction of -3 without its sign, an infinity's
// fraction a NaN or of the wrong sign, the two parts swapped), the last fails for
// every negative x.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 5 checked, 0 passed, 5 failed
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double m3 = -3.0, p25 = 2.5, inf = INFINITY;
  double i, f;
  f = modf(m3, &i);
  __VERIFIER_assert(!signbit(f));
  f = modf(inf, &i);
  __VERIFIER_assert(isnan(f) || signbit(f));
  f = modf(-inf, &i);
  __VERIFIER_assert(isnan(f) || !signbit(f));
  f = modf(p25, &i);
  __VERIFIER_assert(f == 2.0 || i == 0.5);
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(isfinite(x));
  f = modf(x, &i);
  __VERIFIER_assert(!signbit(f));
  return 0;
}
