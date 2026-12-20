// EXPECT: Proved by base case \(complete unwinding\)
// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: in \[0,-2147483648\)
// EXPECT-NOT: VERIFICATION FAILED
// These legitimate high-bit starts cannot acquire signed-nonnegative bounds.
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
