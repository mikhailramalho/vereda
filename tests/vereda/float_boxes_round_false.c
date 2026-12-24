// EXPECT: ^VERIFICATION FAILED$
// Rounding upward carries 1 plus a tiny number past 1.
extern float __VERIFIER_nondet_float(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
#include <fenv.h>
#pragma STDC FENV_ACCESS ON
int main(void) {
  int m = __VERIFIER_nondet_int();
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 0.5f && x <= 1.0f);
  if (m)
    fesetround(FE_UPWARD);
  float t = 0x1p-30f;
  volatile float v = t;
  float y = x + v;
  __VERIFIER_assert(y <= 1.0f);
  return 0;
}
