// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate .* \+ -1\*0 in \[0,-2147483648\)|Checking base bound k = .* between inductive retries
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The base may find the error before the step finishes this refinement.
// The signed difference j - 0 starts nonnegative but crosses the sign bit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned n = __VERIFIER_nondet_uint();
    if (n <= 0x80000000u) return 0;
    unsigned j = 0;
    // A nondet m keeps the loop's exit test from folding (#1325); assuming
    // the loop did not stop on m keeps its trip count.
    unsigned m = __VERIFIER_nondet_uint();
    while (j < n && j <= m) {
      if (j == 0x80000000u) __VERIFIER_error();
      j += 0x40000000u;
    }
    __VERIFIER_assume(j >= n);
  }
}
