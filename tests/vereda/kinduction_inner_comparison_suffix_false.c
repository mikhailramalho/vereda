// RUN: -m32 --k-induction --max-k-step 1 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 1$
// EXPECT: retrying with comparison candidates
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Bound one preserves retry coverage; the reachable error needs a deeper base.
// Valid comparison ranges must not suppress a violation after the loop.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1) return 0;
  for (int i = 0; i < 1000; ++i) {
    int j = 0;
    while (j != n) {
      if (__VERIFIER_nondet_int()) break;
      if (j < 0 || j > n) return 0;
      if (__VERIFIER_nondet_int()) ++j;
      else {
        ++j;
        if (j != n) ++j;
      }
    }
    if (i == 3 && j == 3) __VERIFIER_error();
  }
}
