// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// Each iteration resets the private buffer and changes only byte i.
// Its neighbor stays 1, so the two bytes always sum to 3.
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned char buf[4] = {1, 1, 1, 1};
    unsigned i = __VERIFIER_nondet_uint() & 3;
    buf[i] = 2;
    state = buf[i] + buf[(i + 1) & 3];
    if (state != 3)
      reach_error();
  }
}
