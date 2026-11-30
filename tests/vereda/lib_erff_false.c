// Each assertion is wrong for some values only: erff is 1 from about 3.92
// on, and zero only at the zeros.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
extern float erff(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  __VERIFIER_assert(erff(x) < 1);
  __VERIFIER_assert(erff(x) != 0);
  return 0;
}
