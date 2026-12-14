// From #1759
// The count decreases from n to 1, giving C(n+1,3) in total.
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), s = 0;
  __VERIFIER_assume(n <= 12);
  for (unsigned i = n; i != 0; --i)
    for (unsigned j = 0; j < i; ++j)
      s += j;
  __VERIFIER_assert(n != 12 || s != (n + 1) * n * (n - 1) / 6);
}

// Vereda: unmet EXPECT: FAILED .*__VERIFIER_assert
// MODE: FUTURE
// Vereda: verdict FAILED
