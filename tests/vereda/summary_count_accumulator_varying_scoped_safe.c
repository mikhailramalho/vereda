// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
// EXPECT-NOT: Unwinding loop
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), d = __VERIFIER_nondet_uint();
  unsigned s = 17;
  __VERIFIER_assume(n <= 20 && d <= 7);
  if (d & 1) {
    for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < i; ++j)
        s -= d;
    __VERIFIER_assert(s == 17 - d * (n * (n - 1) / 2));
  } else {
    for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < i; ++j)
        s += d;
    __VERIFIER_assert(s == 17 + d * (n * (n - 1) / 2));
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict FAILED
