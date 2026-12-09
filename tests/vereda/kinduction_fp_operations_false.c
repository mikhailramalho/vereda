// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step FP abstraction SAT; solving exact step
// EXPECT: Inductive step k = 1 inconclusive
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (!(x >= 2.0f && x <= 4.0f)) return 0;
  float q = 0.0f, r = 0.0f;
  for (unsigned i = 0; i < 100; ++i) {
    __VERIFIER_assert(q == r);
    q = x * 2.0f;
    r = x / 2.0f;
  }
}
