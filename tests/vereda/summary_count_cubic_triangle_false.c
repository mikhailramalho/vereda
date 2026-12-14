// From #1759
// The inner sum is C(i,2). C(3001,3) wraps at 32 bits.
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long s = 7;
  for (unsigned long i = 0; i < 3001; ++i)
    for (unsigned long j = 0; j < i; ++j)
      s += j;
  __VERIFIER_assert(!(s == 7 + (unsigned long)4499999500ULL));
}

// Vereda: unmet EXPECT: FAILED .*__VERIFIER_assert
// MODE: FUTURE
// Vereda: verdict FAILED
