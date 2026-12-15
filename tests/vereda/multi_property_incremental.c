// Under --incremental-bmc, --multi-property moves to the next bound while
// only loops fail, then shows a counterexample for each failed assertion.
// RUN: --no-summarize-array-loops --incremental-bmc --multi-property
// EXPECT: Bound 1 too small
// EXPECT: (\[COUNTEREXAMPLE\][\s\S]*){2}
// EXPECT-NOT: (\[COUNTEREXAMPLE\][\s\S]*){3}|Bound 2 too small
// EXPECT: Properties: 2 checked, \d+ passed, 2 failed, \d+ not checked
// EXPECT: VERIFICATION FAILED
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int x = __VERIFIER_nondet_int();
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 2 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 2 && i < n; i++)
    x++;
  __VERIFIER_assume(n >= 2);
  __VERIFIER_assert(x != 3);
  __VERIFIER_assert(x != 4);
  return 0;
}
