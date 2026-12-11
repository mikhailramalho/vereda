// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Bounds on j do not fix the value chosen during the final iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned j = 0, value = 0;
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 3 after the loop keeps its trip count.
    unsigned m = __VERIFIER_nondet_uint();
    while (j < 3 && j < m) {
      value = __VERIFIER_nondet_uint();
      ++j;
    }
    __VERIFIER_assume(m >= 3);
    if (value) __VERIFIER_error();
  }
}
