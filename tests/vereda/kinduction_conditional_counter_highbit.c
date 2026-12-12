// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: \+ -1\*-2147483648 in \[0,-2147483648\)
// EXPECT-NOT: (?<!-1\*-2147483648) in \[0,-2147483648\)
// EXPECT-NOT: VERIFICATION FAILED
// The distance from the high-bit start can be nonnegative. Neither
// counter itself can acquire a signed-nonnegative bound.
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 2147483648u, j = 2147483648u;
  while (i < 2147483678u) {
    i += 3;
    if (i & 1u)
      j += 3;
    __VERIFIER_assert(j >= 2147483648u);
  }
}
