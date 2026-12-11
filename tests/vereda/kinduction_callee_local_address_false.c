// RUN: --property unreach-call -m32 --k-induction --max-k-step 8
// RUN: --property unreach-call -m64 --k-induction --max-k-step 8
// The callee leaves its local's address in an integer global. The next call's
// local takes the same stack slot, so the comparison holds and the error is
// reached. A walk gives every local an address apart from the earlier, dead
// ones, so a step that admitted this local would prove the program safe. Only
// the capture test of the local refuses it: no pointer is stored anywhere.
// EXPECT: k-induction with allocation in the loop or its calls
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned long addr;
int hit;
void remember(void) {
  int x = 1;
  if ((unsigned long)&x == addr)
    hit = x;
  addr = (unsigned long)&x;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    remember();
    if (hit)
      reach_error();
  }
}
