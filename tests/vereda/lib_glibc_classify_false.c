// Each assertion is wrong for a few values only: __isnan(x) for a NaN,
// __isinf(x) >= 0 for -inf, __isinff(f) <= 0 for +inf, and a clear sign bit
// for the zero -0.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 6 checked, 0 passed, 6 failed
extern int __isnan(double);
extern int __isnanf(float);
extern int __isinf(double);
extern int __isinff(float);
extern int __signbit(double);
extern int __signbitf(float);
extern double __VERIFIER_nondet_double(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assert(!__isnan(x));
  __VERIFIER_assert(__isinf(x) >= 0);
  float f = __VERIFIER_nondet_float();
  __VERIFIER_assert(!__isnanf(f));
  __VERIFIER_assert(__isinff(f) <= 0);
  double z = __VERIFIER_nondet_double();
  float g = __VERIFIER_nondet_float();
  __VERIFIER_assume(z == 0 && g == 0);
  __VERIFIER_assert(!__signbit(z));
  __VERIFIER_assert(!__signbitf(g));
  return 0;
}
