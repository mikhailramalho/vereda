// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step FP abstraction UNSAT
// EXPECT: Proved by k-induction
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  float d = __VERIFIER_nondet_float();
  if (!(x >= 1.0f && x <= 10.0f && d >= 1.0f && d <= 10.0f)) return 0;
  unsigned q = 3, r = 0;
  for (unsigned i = 0; i < 100; ++i) {
    __VERIFIER_assert(q == r + 3);
    q += (unsigned)(x * d) + (unsigned)(x / d);
    r += (unsigned)(x * d) + (unsigned)(x / d);
  }
}
