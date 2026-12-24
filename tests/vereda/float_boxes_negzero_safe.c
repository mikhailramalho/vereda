// EXPECT: ^VERIFICATION SUCCESSFUL$
// The sum of the zeros is +0, so the quotient is never negative.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 0.0f && x <= 1.0f);
  float y = 1.0f / (x + x * x - 0.0f + (x == 0.0f ? x : 1.0f));
  __VERIFIER_assert(y >= 0.0f);
  return 0;
}
