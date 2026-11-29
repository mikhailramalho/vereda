// pow's special values (C17 F.10.4.4) for nondet arguments narrowed by
// assumptions; exact integer powers, powers of two rounded at both ends of
// the range, and the loose bounds a non-integer exponent gets, here for
// volatile arguments, which keep clang from folding or rewriting the calls.
// powf and powl agree.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <math.h>
extern double __VERIFIER_nondet_double(void);
extern long double __VERIFIER_nondet_long_double(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double one = 1, m_one = -1, two = 2, m_two = -2, three = 3, m_three = -3, half = 0.5,
                  m_half = -0.5, m_half3 = -1.5, ten = 10, m_two_half = -2.5, big = 0x1p40,
                  e22 = 22, e33 = 33, e1023 = 1023, e1024 = 1024, e1074 = 1074, e1075 = 1075;
  volatile float f2 = 2, fm3 = -3, f21 = 21, f127 = 127, f128 = 128, fm149 = -149, fm150 = -150;
  volatile long double l2 = 2, l10 = 10, l27 = 27, l1500 = 1500, l16383 = 16383, l16384 = 16384,
                       lm16445 = -16445, lm16446 = -16446, l3big = 0x3p2000L, lm1 = -1;
  volatile double e650 = 650;

  double x = __VERIFIER_nondet_double();
  double y = __VERIFIER_nondet_double();
  __VERIFIER_assume(y == 0);
  __VERIFIER_assert(pow(x, y) == 1);

  y = __VERIFIER_nondet_double();
  __VERIFIER_assume(isnan(y));
  __VERIFIER_assert(pow(one, y) == 1 && isnan(pow(two, y)));

  y = __VERIFIER_nondet_double();
  __VERIFIER_assume(isinf(y));
  __VERIFIER_assert(pow(m_one, y) == 1);
  __VERIFIER_assert(pow(half, y) == (y > 0 ? 0 : INFINITY));
  __VERIFIER_assert(pow(m_three, y) == (y > 0 ? INFINITY : 0));

  x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x == 0);
  double r = pow(x, m_three);
  __VERIFIER_assert(isinf(r) && !signbit(r) == !signbit(x));
  __VERIFIER_assert(pow(x, m_two) == INFINITY && pow(x, m_two_half) == INFINITY);
  r = pow(x, three);
  __VERIFIER_assert(r == 0 && !signbit(r) == !signbit(x));
  r = pow(x, two);
  __VERIFIER_assert(r == 0 && !signbit(r));
  r = pow(x, half);
  __VERIFIER_assert(r == 0 && !signbit(r));
  __VERIFIER_assert(pow(x, -INFINITY) == INFINITY);
  r = pow(x, INFINITY);
  __VERIFIER_assert(r == 0 && !signbit(r));

  x = __VERIFIER_nondet_double();
  __VERIFIER_assume(isinf(x));
  r = pow(x, m_three);
  __VERIFIER_assert(r == 0 && !signbit(r) == !signbit(x));
  r = pow(x, m_two);
  __VERIFIER_assert(r == 0 && !signbit(r));
  __VERIFIER_assert(pow(x, three) == x && pow(x, two) == INFINITY && pow(x, half) == INFINITY);
  r = pow(x, m_half);
  __VERIFIER_assert(r == 0 && !signbit(r));

  x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x < 0 && isfinite(x));
  __VERIFIER_assert(isnan(pow(x, half)) && isnan(pow(x, m_half3)));

  __VERIFIER_assert(pow(three, e33) == 5559060566555523.0);
  __VERIFIER_assert(pow(m_three, e33) == -5559060566555523.0);
  __VERIFIER_assert(pow(ten, e22) == 1e22 && pow(ten, m_two) == 0.01);
  __VERIFIER_assert(pow(-m_half3, two) == 2.25 && pow(m_half3, three) == -3.375);
  __VERIFIER_assert(pow(three, m_one) == 1.0 / 3);
  r = pow(three, -e650);
  __VERIFIER_assert(r >= 0 && r <= 0x1p-1022);
  __VERIFIER_assert(pow(m_one, 9007199254740991.0) == -1 && pow(m_one, 0x1p53 + 2) == 1);

  __VERIFIER_assert(pow(two, e1023) == 0x1p1023 && pow(m_two, e1023) == -0x1p1023);
  __VERIFIER_assert(pow(two, e1024) == INFINITY && pow(m_two, e1024) == INFINITY);
  __VERIFIER_assert(pow(two, -e1074) == 0x1p-1074 && pow(half, e1074) == 0x1p-1074);
  r = pow(m_two, -e1075);
  __VERIFIER_assert(r == 0 && signbit(r));
  r = pow(two, -e1075);
  __VERIFIER_assert(r == 0 && !signbit(r));
  __VERIFIER_assert(pow(two, big) == INFINITY && pow(half, big) == 0 && pow(two, -big) == 0);

  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 0 && n <= 30);
  __VERIFIER_assert(pow(two, n) == (double)(1 << n));
  int length = pow(two, n - 1);
  __VERIFIER_assert(n == 0 || length == 1 << (n - 1));

  x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x >= -1000 && x <= 1000);
  __VERIFIER_assert(pow(x, two) == x * x);

  x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x > 1 && x <= 100);
  r = pow(x, half);
  __VERIFIER_assert(r >= 1);
  r = pow(x, m_half);
  __VERIFIER_assert(r >= 0 && r <= 1);

  __VERIFIER_assert(powf(f2, f127) == 0x1p127f && powf(f2, f128) == INFINITY);
  __VERIFIER_assert(powf(f2, fm149) == 0x1p-149f && powf(f2, fm150) == 0);
  __VERIFIER_assert(powf(fm3, f21) == -10460353203.0f);

  long double l = __VERIFIER_nondet_long_double();
  long double ly = __VERIFIER_nondet_long_double();
  __VERIFIER_assume(isnan(l) && ly == 0);
  __VERIFIER_assert(powl(l, ly) == 1);
  __VERIFIER_assert(powl(l2, l16383) == 0x1p16383L && powl(l2, l16384) == INFINITY);
  __VERIFIER_assert(powl(l2, lm16445) == 0x1p-16445L && powl(l2, lm16446) == 0);
  __VERIFIER_assert(powl(l2, l1500) == 0x1p1500L && powl(l10, l27) == 1e27L);
  __VERIFIER_assert(powl(l3big, lm1) == 1 / l3big);
  return 0;
}
