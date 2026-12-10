// RUN: -m32 --k-induction --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 32 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
unsigned value;
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint()) {
    value = 0;
    unsigned j = 0;
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // m >= 17 after the loop keeps its trip count.
    unsigned m = __VERIFIER_nondet_uint();
    while (j < 17 && j < m) {
      value = 17;
      ++j;
    }
    __VERIFIER_assume(m >= 17);
    if (outer == 0 && value == 17) __VERIFIER_error();
    outer = 1;
  }
}
