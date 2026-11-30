// float_fold_fp80_known_nan.c with assertions that hold for no NaN: each
// fails, as does the last, since a long double operation without a NaN
// operand is not known to give a NaN.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 9 checked, 0 passed, 9 failed, 0 not checked
#include <math.h>
extern long double __VERIFIER_nondet_long_double(void);
extern void __VERIFIER_assert(int);
double zero;
void init(void) { zero = 0.0; }
long double widen(double d) { return d; }
int nan_ld(long double v) { return v != v; }
int nan_d(double v) { return v != v; }
int main(void) {
  init();
  long double n = widen(zero / zero), x = __VERIFIER_nondet_long_double();
  __VERIFIER_assert(n == n);
  __VERIFIER_assert(n < x || n >= x);
  __VERIFIER_assert(!isnan(n));
  __VERIFIER_assert(fpclassify(n) != FP_NAN);
  __VERIFIER_assert(!isnan(n * x));
  __VERIFIER_assert(!nan_ld(-n));
  __VERIFIER_assert(!nan_ld(sqrtl(n)));
  __VERIFIER_assert(!nan_d((double)(n + x)));
  __VERIFIER_assert(nan_ld(x + x));
  return 0;
}
