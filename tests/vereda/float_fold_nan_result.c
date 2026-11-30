// A NaN computed from constants the walk knows folds as a NaN (#590):
// comparisons with it are unordered, isnan and fpclassify see a NaN, and
// arithmetic on it, also with a nondet operand, gives a NaN, so all of it
// folds and no formula is left.
// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assert(int);
double zero, one, inf;
float fone;
void init(void) {
  zero = 0.0;
  one = 1.0;
  inf = INFINITY;
  fone = 1.0f;
}
int main(void) {
  init();
  double n[] = {sqrt(-one), zero / zero, inf - inf, inf * zero, fmod(one, zero),
                acos(2 * one), pow(-2 * one, 0.5)};
  for (int i = 0; i < 7; ++i)
    __VERIFIER_assert(isnan(n[i]) && n[i] != n[i] && !(n[i] < one) && !(n[i] >= one) &&
                      fpclassify(n[i]) == FP_NAN && !isinf(n[i]) && isunordered(n[i], one));
  float f = sqrtf(-fone);
  __VERIFIER_assert(isnan(f) && f != f && !(f > fone) && isnan((double)f) && isnan(f * fone));
  double x = __VERIFIER_nondet_double(), r = n[0];
  __VERIFIER_assert(!(r < x) && !(r == x) && r != x && isnan(r + x) && isnan(x / r));
  __VERIFIER_assert(isnan(-r) && isnan(fabs(r)) && isnan(copysign(r, -one)) && isnan(sin(r)) &&
                    (r ? 1 : 0));
  return 0;
}
