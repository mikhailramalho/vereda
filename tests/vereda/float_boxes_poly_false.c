// EXPECT: ^VERIFICATION FAILED$
// The bound is reached exactly at x = 1.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 0.0f && x <= 1.0f);
  float r = 1.0f + 0.5f * x - 0.125f * x * x + 0.0625f * x * x * x;
  __VERIFIER_assert(r >= 0.9f && r < 1.4375f);
  return 0;
}
