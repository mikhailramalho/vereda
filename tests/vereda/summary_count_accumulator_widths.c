// The accumulator's width, not the loop counter's, sets its modular sum.
// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  unsigned char small = 250;
  unsigned long long large = 0x100000000ULL;
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < m; ++j) {
      small += 3;
      large += 7;
    }
  __VERIFIER_assert(small == (unsigned char)(250 + 3 * n * m));
  __VERIFIER_assert(large == 0x100000000ULL + 7ULL * n * m);
}
// Vereda: unmet EXPECT: Summarised 1 array loop\(s\)
// MODE: FUTURE
// Vereda: verdict FAILED
