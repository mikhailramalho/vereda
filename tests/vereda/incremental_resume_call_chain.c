// Return through multiple suspended callers and continue within their blocks.
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps --incremental-solver
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps -DSIZE=2000
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
#ifndef SIZE
#define SIZE 12
#endif

static int inner(int step) {
  int result = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= SIZE after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < SIZE && i < n; i += step)
    ++result;
  __VERIFIER_assume(n >= SIZE);
  return result;
}

static int middle(int x, int step) {
  return x + inner(step) + x * 2;
}

int main(void) {
  int step = __VERIFIER_nondet_int();
  __VERIFIER_assume(step == 1);
  int sum = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i)
    sum += middle(i, step) + i;
  __VERIFIER_assume(n >= 3);
  __VERIFIER_assert(sum == 3 * SIZE + 12);
}
