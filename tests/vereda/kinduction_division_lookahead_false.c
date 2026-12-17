// RUN: --property unreach-call -m32 --k-induction --max-k-step 4
// RUN: --property unreach-call -m64 --k-induction --max-k-step 4
// EXPECT: Inductive step division abstraction SAT; solving exact step
// EXPECT: Checking base bound k = 3 before extending a refined step
// EXPECT: Resuming inductive step at bound 2
// EXPECT: Checking base bound k = 4 before extending a refined step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary step can start at any counter. The first lookahead must
// return to the pending step. The next one reaches the fourth iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned i = 0;
  for (;;) {
    unsigned x = __VERIFIER_nondet_uint();
    unsigned d = __VERIFIER_nondet_uint();
    if (x / 3 > d && i >= 3)
      reach_error();
    ++i;
  }
}
