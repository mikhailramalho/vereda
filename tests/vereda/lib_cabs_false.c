// cabs(3 + ki) is 5 when k is 4, so asserting it never is must fail (for
// k == 4 only).
// EXPECT: ^VERIFICATION FAILED$
#include <complex.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k >= 0 && k <= 4);
  __VERIFIER_assert(cabs(CMPLX(3.0, k)) != 5);
  return 0;
}
