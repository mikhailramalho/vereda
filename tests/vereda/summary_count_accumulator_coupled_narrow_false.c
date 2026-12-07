// RUN: -m32 --unwind 13
// RUN: -m64 --unwind 13
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
// A narrow q wraps after six outer iterations, so the formula without wrap
// fails. Its zero-extended delta is not an affine recurrence of s's width:
// the outer loop is unrolled, not summarised.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 8 && n <= 12 && m >= 1 && m <= 3);
  unsigned s = 0;
  unsigned char q = 250;
  for (unsigned i = 0; i < n; ++i) {
    for (unsigned j = 0; j < m; ++j)
      s += q;
    ++q;
  }
  __VERIFIER_assert(s == m * (250 * n + n * (n - 1) / 2));
  return 0;
}
