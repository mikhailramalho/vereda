// Signed loop limits below zero mean zero iterations, including an empty nest.
// RUN: --unwind 2
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int n = __VERIFIER_nondet_int(), m = __VERIFIER_nondet_int();
  __VERIFIER_assume(n <= 100 && m <= 100);
  int s = -7;
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < m; ++j)
      s -= 3;
  __VERIFIER_assert(s == -7 - 3 * (n > 0 ? n : 0) * (m > 0 ? m : 0));
}
// Vereda: unmet EXPECT: Summarised 1 array loop\(s\)
// MODE: FUTURE
// Vereda: verdict FAILED
