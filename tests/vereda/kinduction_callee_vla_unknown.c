// RUN: -m32 --k-induction --max-k-step 8 --multi-property --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// On 32-bit targets LLVM forwards the constant to state. Keep the step visible.
// Runtime-sized storage allocated once per call uses the ordinary symbolic
// extent and expires at return, just like a constant-sized callee local.
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
void step(unsigned n) {
  unsigned char buf[n];
  unsigned i = __VERIFIER_nondet_uint() % n;
  buf[i] = 3;
  state = buf[i];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step(1 + (__VERIFIER_nondet_uint() & 3));
    if (state != 3)
      reach_error();
  }
}
