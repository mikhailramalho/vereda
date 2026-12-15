// Extending a finite loop needs no unwinding-only query before its known
// bound, but the assertion reached after it must still be checked.
// Candidate-collecting induction bases retain step bounds and exercise
// deferral independently of the finite-tail continuation.
// RUN: --k-induction --no-summarize-array-loops
// RUN: --k-induction --no-summarize-array-loops --incremental-solver
// RUN: --k-induction --no-summarize-array-loops --fresh-solver
// RUN: --k-induction --no-summarize-array-loops --max-k-step 5 --k-step 2
// EXPECT: Deferring unwinding-only solve
// EXPECT: Resuming main
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  if (x == 7) {
    // A nondet n keeps the loop's exit test from folding (#1325); assuming
    // n >= 3 after the loop keeps its trip count.
    unsigned n = __VERIFIER_nondet_uint();
    for (unsigned i = 0; i < 3 && i < n; ++i)
      x += __VERIFIER_nondet_uint();
    __VERIFIER_assume(n >= 3);
    __VERIFIER_assert(x != 42);
  }
}
