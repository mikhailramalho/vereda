// Each assertion fails: the first four hold only for the values a plausible
// mistake in modff would give (a fraction of -3 without its sign, an infinity's
// fraction a NaN or of the wrong sign, the two parts swapped), the last fails for
// every negative x.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 5 checked, 0 passed, 5 failed
#include <math.h>
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float m3 = -3.0f, p25 = 2.5f, inf = INFINITY;
  float i, f;
  f = modff(m3, &i);
  __VERIFIER_assert(!signbit(f));
  f = modff(inf, &i);
  __VERIFIER_assert(isnan(f) || signbit(f));
  f = modff(-inf, &i);
  __VERIFIER_assert(isnan(f) || !signbit(f));
  f = modff(p25, &i);
  __VERIFIER_assert(f == 2.0f || i == 0.5f);
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(isfinite(x));
  f = modff(x, &i);
  __VERIFIER_assert(!signbit(f));
  return 0;
}
