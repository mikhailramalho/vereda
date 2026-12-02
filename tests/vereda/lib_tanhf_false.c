// Each assertion is wrong for some values only: tanhf is 1 from about 9.01
// on, and atanhf is a NaN past +-1 and for a NaN.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern float tanhf(float);
extern float atanhf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(tanhf(x) < 1);
  float y = __VERIFIER_nondet_float();
  __VERIFIER_assert(!__builtin_isnan(atanhf(y)));
  return 0;
}
