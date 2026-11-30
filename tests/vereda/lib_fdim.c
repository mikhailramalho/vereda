// fdim is x - y when x > y and +0 otherwise, a NaN when either argument is
// one (C17 7.12.12.1, F.10.9.1); nan gives a quiet NaN whatever its string
// (7.12.11.2), here one it may not even read. For every nondet pair, then
// for known values through volatile locals.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern double fdim(double, double);
extern double nan(const char *);
extern double __VERIFIER_nondet_double(void);
extern char *__VERIFIER_nondet_pointer(void);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double(), y = __VERIFIER_nondet_double();
  double r = fdim(x, y);
  __VERIFIER_assert(x > y              ? r == x - y
                    : x != x || y != y ? r != r
                                       : r == 0 && !__builtin_signbit(r));
  double n = nan(__VERIFIER_nondet_pointer());
  __VERIFIER_assert(n != n && fdim(n, x) != fdim(n, x) &&
                    fdim(x, n) != fdim(x, n));

  volatile double four = 4, one = 1, nz = -0.0, inf = __builtin_inf(),
                  big = 1e308;
  __VERIFIER_assert(fdim(four, one) == 3 && fdim(one, four) == 0 &&
                    fdim(four, -one) == 5);
  __VERIFIER_assert(fdim(big, -big) == __builtin_inf() && fdim(inf, inf) == 0 &&
                    fdim(-inf, one) == 0);
  r = fdim(nz, -nz);
  __VERIFIER_assert(r == 0 && !__builtin_signbit(r));
  return 0;
}
