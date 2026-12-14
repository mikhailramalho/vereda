// Only summarising the outer loop reaches this failure past the bound.
// RUN: --unwind 2
// RUN: --max-k-step 1
// EXPECT: FAILED +\[main\.assertion\.\d+\].*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint(), s = 11;
  __VERIFIER_assume(n >= 5 && n <= 100 && m >= 5 && m <= 100);
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < m; ++j)
      s += 3;
  __VERIFIER_assert(s != 11 + 3 * n * m);
}
// Vereda: unmet EXPECT: FAILED +\[main\.assertion\.\d+\].*__VERIFIER_assert
// MODE: FUTURE
