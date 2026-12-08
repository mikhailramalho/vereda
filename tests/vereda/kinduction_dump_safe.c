// RUN: --k-induction --max-k-step 3 --dump-smt-too
// EXPECT: Inductive step walk time:
// EXPECT: Inductive step solving time:
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = 0;
  while (x < 100) {
    ++x;
    __VERIFIER_assert(x <= 100);
  }
}
