// pow, powf and powl in the 32-bit models: powers of two through the
// whole range, an exact odd power, a negative zero's sign, and long
// double's wider exponent.
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double two = 2, m_three = -3, e33 = 33, e1024 = 1024;
  volatile float f2 = 2, fm150 = -150;
  volatile long double l2 = 2, l16383 = 16383;
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= -1074 && n <= 1023);
  double r = pow(two, n);
  __VERIFIER_assert(r > 0 && r == ldexp(1, n));
  __VERIFIER_assert(pow(two, e1024) == INFINITY);
  __VERIFIER_assert(pow(m_three, e33) == -5559060566555523.0);
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x == 0);
  r = pow(x, m_three);
  __VERIFIER_assert(isinf(r) && !signbit(r) == !signbit(x));
  __VERIFIER_assert(powf(f2, fm150) == 0);
  __VERIFIER_assert(powl(l2, l16383) == 0x1p16383L);
  return 0;
}
