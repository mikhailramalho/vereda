// As fenv_long_double, but expecting the conversion to double to round to
// nearest under any mode: wrong only upward (#524).
// EXPECT: ^  FAILED +\[main\.assertion\.1\]  line 15  __VERIFIER_assert$
// EXPECT: ^VERIFICATION FAILED$
#include <fenv.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  volatile long double third = 0x1.5555555555555554p-2L;
  int m = __VERIFIER_nondet_int();
  int mode = m == 0 ? FE_TONEAREST : m == 1 ? FE_DOWNWARD : m == 2 ? FE_UPWARD : FE_TOWARDZERO;
  fesetround(mode);
  double a = third;
  __VERIFIER_assert(a == 0x1.5555555555555p-2);
  return 0;
}
