// Resume a callee loop, return its value and finish the caller's iteration.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);

static int count(int n) {
  int result = 0;
  // A nondet m keeps the loop's exit test from folding (#1325); assuming
  // m >= n after the loop keeps its trip count.
  int m = __VERIFIER_nondet_int();
  for (int j = 0; j < n && j < m; ++j)
    ++result;
  __VERIFIER_assume(m >= n);
  return result;
}

int main(void) {
  int sum = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i)
    sum += count(5);
  __VERIFIER_assume(n >= 3);
  __VERIFIER_assert(sum != 15);
}
