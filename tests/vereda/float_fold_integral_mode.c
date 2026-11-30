// rint and nearbyint round in the mode fesetround last set (vereda.py builds
// a source that calls it with -frounding-math), also on constants the walk
// folds, while floor, ceil, trunc and round ignore the mode. Results as a
// native run built with -frounding-math gives them (#590). Each mode is a
// known constant here, so all of it folds and no formula is left.
// RUN: --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
#include <fenv.h>
#include <math.h>
extern void __VERIFIER_assert(int);
double a, c;
float b;
void init(void) {
  a = 2.7;
  b = -2.5f;
  c = 2.3;
}
int main(void) {
  init();
  __VERIFIER_assert(rint(a) == 3.0 && nearbyintf(b) == -2.0f && rint(c) == 2.0);
  fesetround(FE_DOWNWARD);
  __VERIFIER_assert(rint(a) == 2.0 && nearbyint(a) == 2.0 && rintf(b) == -3.0f &&
                    nearbyintf(b) == -3.0f);
  __VERIFIER_assert(ceil(a) == 3.0 && roundf(b) == -3.0f && truncf(b) == -2.0f);
  fesetround(FE_UPWARD);
  __VERIFIER_assert(rint(c) == 3.0 && nearbyint(c) == 3.0 && rintf(b) == -2.0f &&
                    floor(a) == 2.0);
  fesetround(FE_TOWARDZERO);
  __VERIFIER_assert(rint(a) == 2.0 && nearbyintf(b) == -2.0f && round(a) == 3.0);
  return 0;
}
