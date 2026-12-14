// From #1759
// C(259,3) mod 256 differs from C(3,3) mod 256.
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned char s = 0;
  for (unsigned i = 0; i < 259; ++i)
    for (unsigned j = 0; j < i; ++j)
      s += j;
  __VERIFIER_assert(!(s == 129));
}

// Vereda: unmet EXPECT: FAILED .*__VERIFIER_assert
// MODE: FUTURE
// Vereda: verdict FAILED
