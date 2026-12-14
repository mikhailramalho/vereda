// A supported update to q must not hide s's dependency on q's prior state.
// RUN: --unwind 2
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  unsigned s = 0, q = 3;
  __VERIFIER_assume(n >= 8 && n <= 20 && m >= 8 && m <= 20);
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < m; ++j) {
      s += q;
      ++q;
    }
  __VERIFIER_assert(s == 0 && q == 0);
}
// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict FAILED
