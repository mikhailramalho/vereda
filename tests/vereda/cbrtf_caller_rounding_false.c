// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <fenv.h>
extern float cbrtf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float x = 2;
  fesetround(FE_DOWNWARD);
  union {
    float f;
    unsigned u;
  } r = {.f = cbrtf(x)};
  __VERIFIER_assert(r.u == 0x3fa14518U);
}
