// EXPECT: ^VERIFICATION FAILED$
// NaN passes the range test and fails the claim.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(!(x < 0.0f || x > 1.0f));
  float y = x * x - x;
  __VERIFIER_assert(y <= 0.5f);
  return 0;
}
