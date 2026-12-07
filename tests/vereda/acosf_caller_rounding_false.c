// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <fenv.h>
extern float acosf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float x = 0;
  fesetround(FE_DOWNWARD);
  union {
    float f;
    unsigned u;
  } r = {.f = acosf(x)};
  __VERIFIER_assert(r.u == 0x3fc90fdbU);
}
