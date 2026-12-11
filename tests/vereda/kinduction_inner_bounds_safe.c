// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Reachable inner cut; retrying with its transition
// EXPECT: Proved by k-induction
// The exit guard gives j >= n; the checked candidate supplies j <= n.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
int main(void) {
  for (unsigned i = 0; i < 1000; ++i) {
    unsigned n = __VERIFIER_nondet_uint();
    if (n < i || n > 1000) return 0;
    unsigned j = i;
    while (j < n) {
      if (j < i) __VERIFIER_error();
      ++j;
    }
    if (j > n) __VERIFIER_error();
  }
}
