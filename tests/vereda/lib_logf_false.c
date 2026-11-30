// Each assertion is wrong for some values only: logf is negative below 1,
// and log1pf is a NaN below -1.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern float logf(float);
extern float log1pf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(logf(x) >= 0);
  __VERIFIER_assert(!__builtin_isnan(log1pf(x)));
  return 0;
}
