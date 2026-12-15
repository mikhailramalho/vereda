// --unlimited-k-steps raises the bound past --max-k-step's 50 until the
// verdict no longer depends on it: the bug here needs 120 iterations.
// --k-step 2 checks every other bound and still gets there (#84): at 63,
// the whole finite run fits before the next scheduled bound. The
// walks print no line per iteration: at each bound they repeat every
// iteration, and an unbounded run wrote gigabytes of them.
// RUN: --no-summarize-array-loops --incremental-bmc --unlimited-k-steps --k-step 2
// EXPECT: Checking bound k = 63$
// EXPECT-NOT: Checking bound k = 121$
// EXPECT-NOT: Checking bound k = 2$
// EXPECT-NOT: Unwinding loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int i = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 120 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  while (i < 120 && i < n)
    i++;
  __VERIFIER_assume(n >= 120);
  __VERIFIER_assert(i != 120);
  return 0;
}
