// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// This __VERIFIER_assert does not stop the run, so the analysis's x in [0,3]
// at the first loop's header is wrong. The second loop's step assumes it
// there; the first loop's step refutes and drops it, so the second loop's
// step must be walked again without it. Kept, it would prove the program.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    x++;
  }
  while (__VERIFIER_nondet_uint())
    if (x == 6)
      reach_error();
}
