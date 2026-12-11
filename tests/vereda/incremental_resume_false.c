// New iterations must extend existing claims without retaining the old bound check.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 10
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int i, a[8];
int main(void) {
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 8 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (i = 0; i < 8 && i < n; ++i) {
    a[i] = __VERIFIER_nondet_int();
    __VERIFIER_assert(i < 5);
  }
  __VERIFIER_assume(n >= 8);
}
