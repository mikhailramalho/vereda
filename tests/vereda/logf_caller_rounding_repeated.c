// RUN: -m32 --unwind 7
// RUN: -m64 --unwind 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Same SSA input across changing modes must not reuse the first result.
#include <fenv.h>
#include <math.h>
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float source = 0x1.fffffep-1f;
  float x = source;
  const int modes[6] = {FE_DOWNWARD,  FE_UPWARD,   FE_TOWARDZERO,
                        FE_TONEAREST, FE_DOWNWARD, FE_UPWARD};
  const unsigned expected[6] = {0xb3800001U, 0xb3800000U, 0xb3800000U,
                                0xb3800000U, 0xb3800001U, 0xb3800000U};
  for (unsigned i = 0; i < 6; i++) {
    fesetround(modes[i]);
    union {
      float f;
      unsigned u;
    } a = {.f = logf(x)}, b = {.f = logf(x)};
    __VERIFIER_assert(a.u == expected[i] && b.u == expected[i]);
    __VERIFIER_assert(fegetround() == modes[i]);
    volatile float onehalf = 1.5f;
    __VERIFIER_assert(roundf(onehalf) == 2 && roundf(-onehalf) == -2);
    __VERIFIER_assert(floorf(onehalf) == 1 && ceilf(onehalf) == 2);
    __VERIFIER_assert(truncf(-onehalf) == -1);
  }
}
