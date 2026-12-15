// Independent additive accumulators cross the inner loop's LCSSA phis.
// Symbolic counts include zero and products that wrap modulo 2^32.
// The --unwind 2 runs time out since #1833 removed the nested count summary;
// they return with the general summary (#1834).
// RUN: --max-k-step 1
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  unsigned s = 11, r = 17;
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < m; ++j) {
      s += 3;
      r -= 5;
    }
  __VERIFIER_assert(s == 11 + 3 * n * m);
  __VERIFIER_assert(r == 17 - 5 * n * m);
}
// Vereda: unmet EXPECT: Summarised 1 array loop\(s\)
// MODE: FUTURE
// Vereda: verdict UNKNOWN
