// Under --incremental-bmc, while every path runs a loop of known trip count
// past the bound, the bounds below the one that unwinds it are skipped,
// doubling the bound at most: 1, 2, 4, ..., 512 (#175). The finite tail
// finishes at 512, strictly before the next scheduled bound.
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps
// EXPECT: Checking bound k = 512$
// EXPECT-NOT: Checking bound k = 1001$
// EXPECT-NOT: Checking bound k = 3$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int i = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 1000 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  while (i < 1000 && i < n)
    i++;
  __VERIFIER_assume(n >= 1000);
  __VERIFIER_assert(i == 1000);
  return 0;
}
