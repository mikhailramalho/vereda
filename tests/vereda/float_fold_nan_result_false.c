// float_fold_nan_result.c with assertions that hold for no NaN: each fails.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 6 checked, 0 passed, 6 failed, 0 not checked
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assert(int);
double zero, one, inf;
void init(void) {
  zero = 0.0;
  one = 1.0;
  inf = INFINITY;
}
int main(void) {
  init();
  double a = sqrt(-one), b = zero / zero, c = inf - inf, x = __VERIFIER_nondet_double();
  __VERIFIER_assert(a == a);
  __VERIFIER_assert(!isnan(b));
  __VERIFIER_assert(c < one || c >= one);
  __VERIFIER_assert(fpclassify(acos(2 * one)) != FP_NAN);
  __VERIFIER_assert(a <= x || a > x);
  __VERIFIER_assert(!isnan(-b + x));
  return 0;
}
