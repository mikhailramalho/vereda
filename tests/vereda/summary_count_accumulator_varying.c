// An affine outer-varying delta composes into a quadratic recurrence.
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
// EXPECT-NOT: Unwinding loop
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
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict FAILED
