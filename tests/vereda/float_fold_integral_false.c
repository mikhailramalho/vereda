// float_fold_integral.c with each result replaced by the one a plausible
// wrong fold gives (ties to even for round, away for rint, a lost sign of
// zero, the wrong direction): every assertion fails.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 8 checked, 0 passed, 8 failed, 0 not checked
#include <math.h>
extern double roundeven(double);
extern float roundevenf(float);
extern void __VERIFIER_assert(int);
double d[10];
float f[4];
void init(void) {
  d[0] = 0.5;
  d[1] = 1.5;
  d[2] = 2.5;
  d[3] = -0.5;
  d[4] = -2.5;
  d[5] = -0.0;
  d[6] = INFINITY;
  d[7] = -INFINITY;
  d[8] = 0x1.fffffffffffffp51; // 2^52 - 0.5
  d[9] = 0x1.0000000000001p52; // 2^52 + 1
  f[0] = 2.5f;
  f[1] = -0.5f;
  f[2] = 0x1.fffffep22f; // 2^23 - 0.5
  f[3] = 0x1.000002p23f; // 2^23 + 1
}
// Equal with the same sign, which tells -0 from +0.
static int same(double a, double b) { return a == b && !signbit(a) == !signbit(b); }
int main(void) {
  init();
  __VERIFIER_assert(round(d[2]) == 2.0);
  __VERIFIER_assert(rint(d[2]) == 3.0);
  __VERIFIER_assert(same(ceil(d[3]), 0.0));
  __VERIFIER_assert(floor(d[3]) == -0.0);
  __VERIFIER_assert(trunc(d[8]) == 0x1p52);
  __VERIFIER_assert(same(floor(d[5]), 0.0));
  __VERIFIER_assert(roundevenf(f[0]) == 3.0f);
  __VERIFIER_assert(ceilf(f[1]) == -1.0f);
  return 0;
}
