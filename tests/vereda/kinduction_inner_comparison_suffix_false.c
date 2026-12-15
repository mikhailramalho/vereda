// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: retrying with comparison candidates|Checking base bound k = .* between inductive retries
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Valid comparison ranges must not suppress a violation after the loop.
// The base may find the error before the step finishes this refinement.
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
