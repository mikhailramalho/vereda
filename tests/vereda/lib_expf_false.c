// Each assertion is wrong for some values only: expf is +0 below about
// -103.97 and 1 near zero, and expm1f is -1 below about -17.3.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 3 checked, 0 passed, 3 failed
extern float expf(float);
extern float expm1f(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(expf(x) > 0);
  __VERIFIER_assert(expf(x) != 1);
  __VERIFIER_assert(expm1f(x) > -1);
  return 0;
}
