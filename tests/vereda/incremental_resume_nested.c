// Resume an inner loop without replaying its prefix nondeterministic calls.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8
// EXPECT: \[PROGRESS\] Resuming
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int count = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i) {
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 6 after the loop keeps its trip count.
    int m = __VERIFIER_nondet_int();
    for (int j = 0; j < 6 && j < m; ++j) {
      __VERIFIER_nondet_int();
      ++count;
    }
    __VERIFIER_assume(m >= 6);
  }
  __VERIFIER_assume(n >= 3);
  __VERIFIER_assert(count == 18);
}
