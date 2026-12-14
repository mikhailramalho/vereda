// From #1759
// The inner loop adds 9*q where q starts iteration i at 5-C(i,2).
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 12);
  unsigned s = 7, q = 5;
  for (unsigned i = 0; i < n; ++i) {
    for (unsigned j = 0; j < 9; ++j)
      s += q;
    q -= i;
  }
  unsigned triples = n * (n - 1) * (n - 2) / 6;
  __VERIFIER_assert(n != 12 || s != 7 + 9 * (5 * n - triples));
}

// Vereda: unmet EXPECT: FAILED .*__VERIFIER_assert
// MODE: FUTURE
// Vereda: verdict FAILED
