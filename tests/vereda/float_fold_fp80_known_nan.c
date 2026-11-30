// A double NaN widened to long double natively has bits nobody knows, but
// it is a NaN (#606): comparisons with it are unordered, isnan, fpclassify
// and llvm.is.fpclass see a NaN, and arithmetic on it, also with a nondet
// operand, gives a NaN, so all of it folds and no formula is left.
// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include <math.h>
extern long double __VERIFIER_nondet_long_double(void);
extern void __VERIFIER_assert(int);
double zero;
long double one;
void init(void) {
  zero = 0.0;
  one = 1.0L;
}
long double widen(double d) { return d; }
int nan_ld(long double v) { return v != v; }
int nan_d(double v) { return v != v; }
int main(void) {
  init();
  long double n = widen(zero / zero), x = __VERIFIER_nondet_long_double();
  __VERIFIER_assert(n != n);
  __VERIFIER_assert(!(n == one) && !(n < x) && !(n >= x));
  __VERIFIER_assert(isnan(n));
  __VERIFIER_assert(fpclassify(n) == FP_NAN);
  __VERIFIER_assert(__builtin_isfpclass(n, 0x103));
  __VERIFIER_assert(!__builtin_isfpclass(n, 0x110));
  __VERIFIER_assert(isnan(n + one) && isnan(one / n));
  __VERIFIER_assert(isnan(n * x) && isnan(x - n));
  __VERIFIER_assert(nan_ld(-n) && nan_ld(fabsl(n)));
  __VERIFIER_assert(nan_ld(sqrtl(n)) && nan_ld(floorl(n)));
  __VERIFIER_assert(nan_d((double)(n + x)));
  return 0;
}
