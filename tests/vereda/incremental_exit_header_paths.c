// RUN: --incremental-bmc --max-k-step 4 --no-summarize-array-loops
// RUN: --incremental-bmc --max-k-step 4 --no-summarize-array-loops --fresh-solver
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 4);
  unsigned left = 0, right = 0;
  while (counter++ < n) {
    if (__VERIFIER_nondet_uint())
      ++left;
    else
      ++right;
  }
  __VERIFIER_assert(counter == n + 1);
  __VERIFIER_assert(left + right == n);
}
