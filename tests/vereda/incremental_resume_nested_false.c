// A bug first reachable in a later outer iteration keeps its property id and
// witness across checkpoints at different nesting depths.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8 --witness -
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: FAILED\s+\[reach_error\.assertion\.1\]
// EXPECT: entry_type: "violation_sequence"
// EXPECT: value: "\\\\result == 7"
// EXPECT: type: "target"
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __assert_fail(const char *, const char *, unsigned, const char *);
void reach_error(void) { __assert_fail("0", __FILE__, __LINE__, "reach_error"); }

int main(void) {
  int token = __VERIFIER_nondet_int();
  __VERIFIER_assume(token >= 0 && token < 8);
  // A nondet n keeps the loop's exit test from folding (#1325); assuming
  // n >= 3 after the loop keeps its trip count.
  int n = __VERIFIER_nondet_int();
  for (int i = 0; i < 3 && i < n; ++i) {
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 6 after the loop keeps its trip count.
    int m = __VERIFIER_nondet_int();
    for (int j = 0; j < 6 && j < m; ++j)
      if (i == 2 && j == 4 && token == 7)
        reach_error();
    __VERIFIER_assume(m >= 6);
  }
  __VERIFIER_assume(n >= 3);
}
