// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
// EXPECT-NOT: Unwinding loop
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_uint(), s = 7;
  __VERIFIER_assume(n >= 65536 && n <= 65538);
  for (unsigned long i = 0; i < n; ++i)
    for (unsigned long j = 0; j < i; ++j)
      s += 3;
  unsigned long a = n, b = n - 1;
  if (a % 2 == 0) a /= 2; else b /= 2;
  __VERIFIER_assert(s == 7 + 3 * (a * b));
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict FAILED
