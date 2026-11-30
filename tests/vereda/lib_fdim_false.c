// Each assertion is wrong for some values only: fdim is +0 when x < y, and
// nan's result is a NaN for every string.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern double fdim(double, double);
extern double nan(const char *);
extern double __VERIFIER_nondet_double(void);
extern char *__VERIFIER_nondet_pointer(void);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double(), y = __VERIFIER_nondet_double();
  __VERIFIER_assert(fdim(x, y) != 0 || x == y);
  __VERIFIER_assert(!__builtin_isnan(nan(__VERIFIER_nondet_pointer())));
  return 0;
}
