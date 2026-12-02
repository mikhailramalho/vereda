// Each assertion is wrong for a few values only: no subnormal double, no
// zero float, and no NaN long double.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 3 checked, 0 passed, 3 failed
extern int __fpclassify(double);
extern int __fpclassifyf(float);
extern int __fpclassifyl(long double);
extern double __VERIFIER_nondet_double(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assert(__fpclassify(x) != 3);
  float f = __VERIFIER_nondet_float();
  __VERIFIER_assert(__fpclassifyf(f) != 2);
  long double l = __VERIFIER_nondet_double();
  __VERIFIER_assert(__fpclassifyl(l) != 0);
  return 0;
}
