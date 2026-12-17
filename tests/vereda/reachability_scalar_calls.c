// RUN: --property unreach-call --k-induction --max-k-step 1 --witness -
// RUN: --property unreach-call --incremental-bmc --max-k-step 1 --witness -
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
