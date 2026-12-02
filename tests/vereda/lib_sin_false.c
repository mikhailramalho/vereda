// Each assertion is wrong for some values only: sin is zero only at the
// zeros, and cos is 1 below about 1.05e-8.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern double sin(double);
extern double cos(double);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x > -10 && x < 10);
  __VERIFIER_assert(sin(x) != 0);
  __VERIFIER_assert(cos(x) != 1);
  return 0;
}
