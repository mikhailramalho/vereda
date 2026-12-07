// RUN: -m32 --k-induction --k-step 2 --max-k-step 5
// RUN: -m64 --k-induction --k-step 2 --max-k-step 5
// EXPECT: Resuming inductive step at bound 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x == 0);
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x != 4);
    x = x < 5 ? x + 1 : 5;
  }
}
