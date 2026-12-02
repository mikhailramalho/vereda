// An increment that depends on the outer index is not invariant: fall back.
// RUN: --unwind 2
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), s = 0;
  __VERIFIER_assume(n >= 8 && n <= 20);
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < i; ++j)
      ++s;
  __VERIFIER_assert(s == n * (n - 1) / 2);
}
