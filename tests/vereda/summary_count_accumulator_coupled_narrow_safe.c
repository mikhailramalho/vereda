// RUN: -m32 --unwind 13
// RUN: -m64 --unwind 13
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A narrow q wraps after six outer iterations: s adds the wrapped values.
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
  // 250..255 then 0..n-7.
  __VERIFIER_assert(s == m * (1515 + (n - 6) * (n - 7) / 2));
  return 0;
}
