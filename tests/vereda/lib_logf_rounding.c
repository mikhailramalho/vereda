// Exact glibc 2.42 results under every rounding mode, including +0 at
// one under downward rounding and the subnormal normalization boundary.
// RUN: -m32 --unwind 9
// RUN: -m64 --unwind 9
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: KNOWNBUG
// Linked libm models still round to nearest after fesetround (#920).
#include <fenv.h>
extern float logf(float);
extern void __VERIFIER_assert(int);
static const unsigned inputs[] = {
    1, 0x007fffff, 0x00800000, 0x3f7fffff, 0x3f800000, 0x3f800001,
    0x7f7fffff};
static const unsigned results[4][7] = {
    {0xc2ce8ed0, 0xc2aeac50, 0xc2aeac50, 0xb3800000, 0, 0x33ffffff,
     0x42b17218},
    {0xc2ce8ed0, 0xc2aeac50, 0xc2aeac50, 0xb3800001, 0, 0x33ffffff,
     0x42b17217},
    {0xc2ce8ecf, 0xc2aeac4f, 0xc2aeac4f, 0xb3800000, 0, 0x34000000,
     0x42b17218},
    {0xc2ce8ecf, 0xc2aeac4f, 0xc2aeac4f, 0xb3800000, 0, 0x33ffffff,
     0x42b17217}};
int main(void) {
  const int modes[] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
  for (unsigned m = 0; m < 4; ++m) {
    __VERIFIER_assert(fesetround(modes[m]) == 0);
    for (unsigned i = 0; i < sizeof(inputs) / sizeof(*inputs); ++i) {
      volatile union { unsigned u; float f; } x = {.u = inputs[i]};
      union { unsigned u; float f; } r = {.f = logf(x.f)};
      __VERIFIER_assert(r.u == results[m][i]);
    }
  }
  return 0;
}
