// With the mode any of the four, rint of a constant does not fold to
// nearest: 2.7 rounds to 3 upward or to nearest and to 2 downward or toward
// zero, so only the first assertion holds (#590).
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: FAILED +\[main\.assertion\.3\]
// EXPECT: Properties: 3 checked, 1 passed, 2 failed, 0 not checked
#include <fenv.h>
#include <math.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
double a;
void init(void) { a = 2.7; }
int main(void) {
  init();
  int m = __VERIFIER_nondet_int();
  int mode = m == 0 ? FE_TONEAREST : m == 1 ? FE_DOWNWARD : m == 2 ? FE_UPWARD : FE_TOWARDZERO;
  fesetround(mode);
  double r = rint(a);
  __VERIFIER_assert(mode == FE_TONEAREST || mode == FE_UPWARD ? r == 3.0 : r == 2.0);
  __VERIFIER_assert(r == 3.0);
  __VERIFIER_assert(r == 2.0);
  return 0;
}
