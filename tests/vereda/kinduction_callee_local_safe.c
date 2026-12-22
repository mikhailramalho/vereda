// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// A function called from the loop keeps a buffer on its stack. The buffer is
// made after the arbitrary header state and dies at the return, and its
// address never leaves the call, so the inductive step takes it.
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
void step(void) {
  unsigned char buf[4] = {1, 1, 1, 1};
  unsigned i = __VERIFIER_nondet_uint() & 3;
  buf[i] = 2;
  state = buf[i] + buf[(i + 1) & 3];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 3)
      reach_error();
  }
}
