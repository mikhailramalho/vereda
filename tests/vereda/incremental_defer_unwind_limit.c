// Do not defer past the configured limit: proving an infeasible cut may
// establish safety even when the finite loop's full bound is unavailable.
// RUN: --no-summarize-array-loops --max-k-step 3
// RUN: --no-summarize-array-loops --max-k-step 4 --k-step 2
// EXPECT: Checking bound k = 3$
// EXPECT-NOT: Deferring unwinding-only solve
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  // A nondet n keeps the loop's exit test from folding (#1325), and gives
  // it no known bound, so no unwinding-only solve is deferred for it;
  // assuming n == 2 after the loop keeps its trip count.
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 2);
  for (unsigned i = 0; i < n; ++i)
    __VERIFIER_nondet_uint();
  __VERIFIER_assume(n == 2);
  if (x * x == 2) {
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 3 after the loop keeps its trip count.
    unsigned m = __VERIFIER_nondet_uint();
    for (unsigned i = 0; i < 3 && i < m; ++i)
      x += __VERIFIER_nondet_uint();
    __VERIFIER_assume(m >= 3);
  }
}
