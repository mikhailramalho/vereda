// Under --incremental-bmc, each bound's formula gets its own file.
// RUN: --dump-smt-too --incremental-bmc --dump-dir out
// EXPECT: ^\[INFO\] Wrote out/formula-k1\.smt2$
// EXPECT: ^\[INFO\] Wrote out/formula-k3\.smt2$
// EXPECT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int s = 0;
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 2 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 2 && i < n; i++)
    s += i;
  __VERIFIER_assume(n >= 2);
  __VERIFIER_assert(s == 1);
  return 0;
}
