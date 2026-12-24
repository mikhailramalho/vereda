// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Float boxes: refuted
// Each iteration reads a new bounded input.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float s = 0.0f;
  for (int i = 0; i < 4; i++) {
    float x = __VERIFIER_nondet_float();
    __VERIFIER_assume(x >= -1.0f && x <= 1.0f);
    s = 0.5f * s + x * x;
  }
  __VERIFIER_assert(s <= 2.0f);
  return 0;
}
