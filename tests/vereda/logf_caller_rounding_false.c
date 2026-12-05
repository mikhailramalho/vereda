// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// Nearest bits are wrong after selecting downward rounding.
#include <fenv.h>
extern float logf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float x = 0x1.fffffep-1f;
  fesetround(FE_DOWNWARD);
  union {
    float f;
    unsigned u;
  } result = {.f = logf(x)};
  __VERIFIER_assert(result.u == 0xb3800000U);
}
