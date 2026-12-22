// RUN: --k-induction --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --incremental-bmc --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(phase == -1LL\)"
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int phase = -1;
void begin(void) {
  if (phase != -1)
    reach_error();
  phase = 4;
}
void finish(void) {
  if (phase != 4)
    reach_error();
  phase = -1;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    begin();
    finish();
  }
  if (phase != -1)
    reach_error();
}
