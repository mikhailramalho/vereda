// RUN: --k-induction --max-k-step 3 --dump-smt-too
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 0;
  while (x < 100 && __VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x != 2);
    ++x;
  }
}
