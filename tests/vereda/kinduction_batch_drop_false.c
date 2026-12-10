// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate %x\S* in
// EXPECT: Dropped loop invariant candidate .*\n.*Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// This __VERIFIER_assert does not stop the run, so the analysis's ranges of
// x and y are both wrong. The candidate x == y ties them, so the model that
// refutes one range refutes the other, and the step drops both after one
// walk. Kept, either would prove the program.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int x = 0, y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    x++;
    __VERIFIER_assert(y < 3);
    y++;
    if (x + y == 12)
      reach_error();
  }
}
