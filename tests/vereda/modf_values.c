// modf and modfl (C17 7.12.6.12, F.10.3.12) split a value into its integral
// part and its fraction, both with the value's sign: the fraction of -3 is
// -0, an infinity's fraction is a zero of its sign, and both parts of a NaN
// are NaN. Clang emits llvm.modf for both; known values go through volatile
// locals so that it cannot fold the calls, then every finite nondet double.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double m3 = -3.0, p25 = 2.5, m25 = -2.5, mh = -0.5, big = 0x1p60,
                  inf = INFINITY, nan = NAN;
  volatile long double lm3 = -3.0L, lm25 = -2.5L, linf = INFINITY;
  double i, f;
  long double li, lf;

  f = modf(m3, &i);
  __VERIFIER_assert(f == 0 && signbit(f) && i == -3.0);
  f = modf(p25, &i);
  __VERIFIER_assert(f == 0.5 && i == 2.0);
  f = modf(m25, &i);
  __VERIFIER_assert(f == -0.5 && i == -2.0);
  f = modf(mh, &i);
  __VERIFIER_assert(f == -0.5 && i == 0 && signbit(i));
  f = modf(big, &i);
  __VERIFIER_assert(f == 0 && !signbit(f) && i == 0x1p60);
  f = modf(inf, &i);
  __VERIFIER_assert(f == 0 && !signbit(f) && i == inf);
  f = modf(-inf, &i);
  __VERIFIER_assert(f == 0 && signbit(f) && i == -inf);
  f = modf(nan, &i);
  __VERIFIER_assert(isnan(f) && isnan(i));

  lf = modfl(lm3, &li);
  __VERIFIER_assert(lf == 0 && signbit(lf) && li == -3.0L);
  lf = modfl(lm25, &li);
  __VERIFIER_assert(lf == -0.5L && li == -2.0L);
  lf = modfl(-linf, &li);
  __VERIFIER_assert(lf == 0 && signbit(lf) && li == -linf);

  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(isfinite(x));
  f = modf(x, &i);
  __VERIFIER_assert(f + i == x && fabs(f) < 1 && i == trunc(x) && signbit(f) == signbit(x));
  return 0;
}
