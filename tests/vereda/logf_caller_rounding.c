// RUN: -m32 --unwind 18
// RUN: -m64 --unwind 18
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native exact boundary results in each caller mode. NaNs are classified,
// not compared by payload. The internal double approximation stays RN.
#include <fenv.h>
extern float logf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
  const unsigned input[17] = {
      0x3f7fffffU, 0x3f800000U, 0x3f800001U, 0x00000001U, 0x007fffffU,
      0x00800000U, 0x00800001U, 0x7f7fffffU, 0x3f000000U, 0x40000000U,
      0x00000000U, 0x80000000U, 0xbf800000U, 0x7f800000U, 0xff800000U,
      0x7fc00000U, 0x7f800001U};
  const unsigned expected[4][17] = {
      {0xb3800000U, 0x00000000U, 0x33ffffffU, 0xc2ce8ed0U, 0xc2aeac50U,
       0xc2aeac50U, 0xc2aeac50U, 0x42b17218U, 0xbf317218U, 0x3f317218U,
       0xff800000U, 0xff800000U, 0xffc00000U, 0x7f800000U, 0xffc00000U,
       0x7fc00000U, 0x7fc00001U},
      {0xb3800001U, 0x00000000U, 0x33ffffffU, 0xc2ce8ed0U, 0xc2aeac50U,
       0xc2aeac50U, 0xc2aeac50U, 0x42b17217U, 0xbf317218U, 0x3f317217U,
       0xff800000U, 0xff800000U, 0xffc00000U, 0x7f800000U, 0xffc00000U,
       0x7fc00000U, 0x7fc00001U},
      {0xb3800000U, 0x00000000U, 0x34000000U, 0xc2ce8ecfU, 0xc2aeac4fU,
       0xc2aeac4fU, 0xc2aeac4fU, 0x42b17218U, 0xbf317217U, 0x3f317218U,
       0xff800000U, 0xff800000U, 0xffc00000U, 0x7f800000U, 0xffc00000U,
       0x7fc00000U, 0x7fc00001U},
      {0xb3800000U, 0x00000000U, 0x33ffffffU, 0xc2ce8ecfU, 0xc2aeac4fU,
       0xc2aeac4fU, 0xc2aeac4fU, 0x42b17217U, 0xbf317217U, 0x3f317217U,
       0xff800000U, 0xff800000U, 0xffc00000U, 0x7f800000U, 0xffc00000U,
       0x7fc00000U, 0x7fc00001U},
  };
  for (unsigned m = 0; m < 4; m++) {
    __VERIFIER_assert(fesetround(modes[m]) == 0);
    for (unsigned i = 0; i < 17; i++) {
      volatile union {
        unsigned u;
        float f;
      } x = {.u = input[i]};
      union {
        unsigned u;
        float f;
      } result = {.f = logf(x.f)};
      if ((expected[m][i] & 0x7fffffffU) > 0x7f800000U)
        __VERIFIER_assert(__builtin_isnan(result.f));
      else
        __VERIFIER_assert(result.u == expected[m][i]);
      __VERIFIER_assert(fegetround() == modes[m]);
    }
  }
}
