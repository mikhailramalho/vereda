// The loop ends after 36 iterations at most, which only the solver knows.
// The walk asks it at iterations 35 and 38, so iteration 37, which no path
// reaches, is walked too, and the assertion after the loop still fails only
// on iteration 36 (#1345).
// RUN: --no-incremental-bmc
// RUN: --no-incremental-bmc --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int a[40];

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n * 3 + 1 < 110 && n < 1000);
  unsigned i;
  for (i = 0; i != n; i++)
    a[i] = i;
  __VERIFIER_assert(i == n && i <= 35);
  __VERIFIER_assert(n == 0 || a[n - 1] == n - 1);
  return 0;
}
