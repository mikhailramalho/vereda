// pow(2, n) is exactly 2^n, which reaches 1e9 at n = 30 only among the
// exponents allowed here.
// EXPECT: ^VERIFICATION FAILED$
#include <math.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double two = 2;
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 0 && n <= 30);
  __VERIFIER_assert(pow(two, n) < 1e9);
  return 0;
}
