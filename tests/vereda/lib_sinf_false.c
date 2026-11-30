// Each assertion is wrong for some values only: sinf is zero only at the
// zeros, and cosf is 1 below about 3.5e-4.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern float sinf(float);
extern float cosf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(sinf(x) != 0);
  __VERIFIER_assert(cosf(x) != 1);
  return 0;
}
