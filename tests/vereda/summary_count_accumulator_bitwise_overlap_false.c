// RUN: -m32 --unwind 260
// RUN: -m64 --unwind 260
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long s = 7, q = -4UL;
  // Odd q shares bit one with 3 after shifting. Each pair contributes
  // twice the even iteration's delta. Adding 3 instead would give 514 more.
  for (unsigned long i = 0; i < 257; ++i)
    for (unsigned long j = 0; j < 2; ++j) {
      s += (q << 1) | 3;
      ++q;
    }
  unsigned long expected = 7 + 514UL * (2 * 256 - 5);
  __VERIFIER_assert(s == expected + 514);
  return 0;
}
