// pow(-0, y) is -0 for a positive odd integer y (C17 F.10.4.4), so the
// result's sign bit is set for that zero only.
// EXPECT: ^VERIFICATION FAILED$
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double three = 3;
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x == 0 || x == 1);
  __VERIFIER_assert(!signbit(pow(x, three)));
  return 0;
}
