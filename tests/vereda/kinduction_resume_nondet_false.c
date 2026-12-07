// RUN: -m32 --k-induction --k-step 1 --max-k-step 10
// RUN: -m64 --k-induction --k-step 1 --max-k-step 10
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Resuming inductive step
// The bug is at iteration 6. The checked iteration reads a nondet and
// assumes on it; after rollback its symbol name is reused.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned d = __VERIFIER_nondet_uint();
    __VERIFIER_assume(d <= 1);
    __VERIFIER_assert(x != 6);
    x = x < 7 ? x + d : 7;
  }
  __VERIFIER_assert(x != 6);
  return 0;
}
