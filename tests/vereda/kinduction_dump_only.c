// RUN: --k-induction --max-k-step 3 --dump-smt-only --dump-dir .
// EXPECT: Wrote .*formula-k3.smt2
// EXPECT: Wrote .*step-k3.smt2
// EXPECT: Stopped at bound 3
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 0;
  while (x < 100 && __VERIFIER_nondet_uint()) {
    ++x;
    __VERIFIER_assert(x <= 100);
  }
}
