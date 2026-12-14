// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 8 && n <= 20 && m >= 8 && m <= 20);
  unsigned long s = 7, q = 3, t = 11;
  for (unsigned long i = 0; i < n; ++i)
    for (unsigned long j = 0; j < m; ++j) { s += q; t += 2*q; ++q; }
  unsigned long k = n*m;
  __VERIFIER_assert(!(s == 7 + 3*k + k*(k-1)/2 && q == 3+k && t == 11 + 6*k + k*(k-1)));
  return 0;
}
// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict FAILED
