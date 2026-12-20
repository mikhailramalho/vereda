// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT: Loop invariant candidate %j.0 \+ -1\*%i.0 in \[-30,1\)
// EXPECT-NOT: in \[0,-2147483648\)
// EXPECT-NOT: VERIFICATION FAILED
// These legitimate high-bit starts cannot acquire signed-nonnegative bounds.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 2147483648u, j = 2147483648u;
  while (i < 2147483678u && __VERIFIER_nondet_uint()) {
    i += 3;
    if (i & 1u)
      j += 3;
    __VERIFIER_assert(j >= 2147483648u);
  }
}
