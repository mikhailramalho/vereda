// Under incremental BMC, --dump-smt-only prints each bound's formula after a
// line naming the bound, without solving, and goes on until the walk finishes
// the loop: at bound 4 its six iterations fit before the next bound.
// Bound 3 only adds iterations of a loop SCEV bounds, so it is skipped.
// RUN: --dump-smt-only --no-summarize-array-loops
// EXPECT: ^; bound 1\n\(set-logic
// EXPECT: ^; bound 2$
// EXPECT: ^; bound 4$
// EXPECT-NOT: ^; bound (3|5|6|7|8)$
// EXPECT-NOT: VERIFICATION
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int s = 0, n = __VERIFIER_nondet_int();
  // A nondet m keeps the loop's exit test from folding (#1325); assuming
  // m >= 6 after the loop keeps its trip count.
  int m = __VERIFIER_nondet_int();
  for (int i = 0; i < 6 && i < m; i++)
    s += n;
  __VERIFIER_assume(m >= 6);
  __VERIFIER_assert(s != 7);
  return 0;
}
