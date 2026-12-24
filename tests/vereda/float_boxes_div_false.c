// EXPECT: ^VERIFICATION FAILED$
// The divisor may be zero.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 0.0f && x <= 2.0f);
  float y = 1.0f / x;
  __VERIFIER_assert(y <= 1e30f);
  return 0;
}
