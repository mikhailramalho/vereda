// Resume an inner loop and finish all enclosing iterations and their suffixes.
// The symbolic step prevents SCEV from skipping the intermediate bounds.
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps --incremental-solver
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps -DSIZE=2000
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

#ifndef SIZE
#define SIZE 20
#endif

int main(void) {
  int step = __VERIFIER_nondet_int();
  __VERIFIER_assume(step == 1);
  int count = 0, suffix = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i) {
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 2 after the loop keeps its trip count.
    int m = __VERIFIER_nondet_int();
    for (int j = 0; j < 2 && j < m; ++j) {
      // A nondet l keeps the loop's exit test from folding (#1325); assuming
      // l >= SIZE after the loop keeps its trip count.
      int l = __VERIFIER_nondet_int();
      for (int k = 0; k < SIZE && k < l; k += step)
        ++count;
      __VERIFIER_assume(l >= SIZE);
      suffix += i + j;
    }
    __VERIFIER_assume(m >= 2);
    suffix += 10 * i;
  }
  __VERIFIER_assume(n >= 3);
  __VERIFIER_assert(count == 6 * SIZE);
  __VERIFIER_assert(suffix == 39);
}
