// As fenv_access_off, but expecting each operation to round to nearest
// whatever the mode: each of the first eleven assertions fails, for the
// modes that round it otherwise, while the last, under round-to-nearest,
// holds (#524).
// RUN: --multi-property
// EXPECT: ^  FAILED +\[main\.assertion\.1\]  line 37  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.2\]  line 38  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.3\]  line 39  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.4\]  line 40  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.5\]  line 41  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.6\]  line 42  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.7\]  line 43  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.8\]  line 44  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.9\]  line 45  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.10\]  line 46  __VERIFIER_assert$
// EXPECT: ^  FAILED +\[main\.assertion\.11\]  line 47  __VERIFIER_assert$
// EXPECT-NOT: FAILED +\[main\.assertion\.12\]
// EXPECT: ^VERIFICATION FAILED$
#include <fenv.h>
#include <math.h>
#pragma STDC FENV_ACCESS OFF
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  volatile float one = 1.0f, tiny = 0x1.8p-24f, two = 2.0f, three = 3.0f, near1 = 0x1.000002p0f,
                 half = 2.5f;
  volatile double third = -0x1.5555555555555p-2;
  volatile int big = 16777217;
  volatile unsigned top = 4294967295u;
  int m = __VERIFIER_nondet_int();
  int mode = m == 0 ? FE_TONEAREST : m == 1 ? FE_DOWNWARD : m == 2 ? FE_UPWARD : FE_TOWARDZERO;
  fesetround(mode);
  float add = one + tiny, sub = -one - tiny, mul = -near1 * near1, div = two / three;
  float trunc = (float)third, si = (float)big, ui = (float)top, sq = sqrtf(two);
  float fm = fmaf(-near1, near1, one), ri = rintf(half), nb = nearbyintf(-half);
  __VERIFIER_assert(add == 0x1.000002p+0f);
  __VERIFIER_assert(sub == -0x1.000002p+0f);
  __VERIFIER_assert(mul == -0x1.000004p+0f);
  __VERIFIER_assert(div == 0x1.555556p-1f);
  __VERIFIER_assert(trunc == -0x1.555556p-2f);
  __VERIFIER_assert(si == 0x1p+24f);
  __VERIFIER_assert(ui == 0x1p+32f);
  __VERIFIER_assert(sq == 0x1.6a09e6p+0f);
  __VERIFIER_assert(fm == -0x1p-22f);
  __VERIFIER_assert(ri == 0x1p+1f);
  __VERIFIER_assert(nb == -0x1p+1f);
  if (mode == FE_TONEAREST)
    __VERIFIER_assert(add == 0x1.000002p+0f && sub == -0x1.000002p+0f && mul == -0x1.000004p+0f &&
                      div == 0x1.555556p-1f && trunc == -0x1.555556p-2f && si == 0x1p+24f &&
                      ui == 0x1p+32f && sq == 0x1.6a09e6p+0f && fm == -0x1p-22f &&
                      ri == 0x1p+1f && nb == -0x1p+1f);
  return 0;
}
