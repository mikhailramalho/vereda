// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// As kinduction_callee_local_safe, but the second read can hit the byte just
// written, so the state can become 4.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
void step(void) {
  unsigned char buf[4] = {1, 1, 1, 1};
  unsigned i = __VERIFIER_nondet_uint() & 3;
  buf[i] = 2;
  state = buf[i] + buf[(i + __VERIFIER_nondet_uint()) & 3];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 3)
      reach_error();
  }
}
