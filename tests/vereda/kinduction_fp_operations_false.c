// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step FP abstraction SAT; solving exact step
// EXPECT: Inductive step k = 1 inconclusive
extern float __VERIFIER_nondet_float(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
// The solver finds x and y one apart; the points that boxes try are not.
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (!(x >= 2.0f && x <= 4.0f)) return 0;
  float y = __VERIFIER_nondet_float();
  if (!(y - x == 1.0f)) return 0;
  float q = 0.0f, r = 0.0f;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 100 after the loop keeps its trip count.
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 100 && i < n; ++i) {
    __VERIFIER_assert(q == r);
    q = x * 2.0f;
    r = x / 2.0f;
  }
  __VERIFIER_assume(n >= 100);
}
