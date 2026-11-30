// lrint rounds in the current rounding mode and lround half away from zero
// (C17 7.12.9.5, 7.12.9.7); glibc on x86 gives LONG_MIN for a NaN or a
// result outside long. Both are odd functions under round to nearest, and
// lround is within one half of its argument, for every nondet argument in
// range; then known values through volatile locals, in each mode.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
#include <limits.h>
extern long lrint(double);
extern long lround(double);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x > -1e15 && x < 1e15);
  long r = lround(x);
  __VERIFIER_assert(r - x <= 0.5 && x - r <= 0.5 && lround(-x) == -r);
  __VERIFIER_assert(lrint(-x) == -lrint(x));

  volatile double a = 2.5, c = 3.5, d = 2.3, half = 0.5, nz = -0.0;
  volatile double big = 0x1p63, edge = 0x1.fffffffffffffp62,
                  qnan = __builtin_nan("");
  __VERIFIER_assert(lrint(a) == 2 && lrint(-a) == -2 && lrint(c) == 4 &&
                    lrint(half) == 0 && lrint(d) == 2);
  __VERIFIER_assert(lround(a) == 3 && lround(-a) == -3 && lround(half) == 1 &&
                    lround(d) == 2 && lround(nz) == 0);
  __VERIFIER_assert(lrint(big) == LONG_MIN && lround(big) == LONG_MIN &&
                    lround(-big) == LONG_MIN);
  __VERIFIER_assert(lrint(edge) == 0x7ffffffffffffc00 &&
                    lround(-edge) == -0x7ffffffffffffc00);
  __VERIFIER_assert(lrint(qnan) == LONG_MIN && lround(qnan) == LONG_MIN);
  fesetround(FE_DOWNWARD);
  __VERIFIER_assert(lrint(d) == 2 && lrint(-d) == -3 && lrint(c) == 3 &&
                    lround(a) == 3);
  fesetround(FE_UPWARD);
  __VERIFIER_assert(lrint(d) == 3 && lrint(-d) == -2 && lrint(-c) == -3 &&
                    lround(-a) == -3);
  fesetround(FE_TOWARDZERO);
  __VERIFIER_assert(lrint(c) == 3 && lrint(-c) == -3 && lrint(-d) == -2);
  return 0;
}
