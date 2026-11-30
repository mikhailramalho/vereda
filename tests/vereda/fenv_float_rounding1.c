// sv-benchmarks' floats-cbmc-regression/float-rounding1 (expected TRUE):
// under FENV_ACCESS OFF the sum rounds in the mode fesetround set, both on
// constants and on nondet floats that the assumptions pin (#524).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
#pragma STDC FENV_ACCESS OFF
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

void roundingTest(float f1, float f2) {
  fesetround(FE_TONEAREST);
  float roundToNearestSum = f1 + f2;
  __VERIFIER_assert(roundToNearestSum == 0x1.000002p+0f);
  fesetround(FE_DOWNWARD);
  float roundDownSum = f1 + f2;
  __VERIFIER_assert(roundDownSum == 0x1.0p+0f);
}

int main(void) {
  float f1 = 0x1.0p+0f;
  float f2 = 0x1.8p-24f;
  roundingTest(f1, f2);
  float f3 = __VERIFIER_nondet_float();
  float f4 = __VERIFIER_nondet_float();
  __VERIFIER_assume(0x1.fffffep-1f < f3 && f3 < 0x1.000002p+0f);
  __VERIFIER_assume(0x1.7ffffep-24f < f4 && f4 < 0x1.800002p-24f);
  roundingTest(f3, f4);
  return 0;
}
