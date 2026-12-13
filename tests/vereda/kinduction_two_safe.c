// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: Resuming inductive step at bound 2
// EXPECT: Proved by k-induction at bound 2
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x != 3);
    // The 0, 5, 1 cycle has gcd one; the interval over them still admits 2 and 3.
    x = x == 0 ? 5 : x == 5 ? 1 : x == 1 ? 0 : x == 2 ? 3 : 6;
  }
}
