// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <fenv.h>
extern double fdim(double, double);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double one = 1, tiny = 0x1p-54;
  fesetround(FE_DOWNWARD);
  __VERIFIER_assert(fdim(one, tiny) == 1);
}
