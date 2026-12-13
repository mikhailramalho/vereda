// Nonzero start and a non-unit step in the inner count.
// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
// EXPECT: Summarised 1 array loop\(s\)
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long s = 11;
  for (unsigned long i = 0; i < 335; ++i)
    for (unsigned long j = 0; j < 3 + 2 * i; ++j)
      s += 5 * j + 2;
  __VERIFIER_assert(!(s == 126386801));
}
