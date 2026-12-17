// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// One incoming store admits zero, so a positive step would be unsound.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  long step[1];
  if (__VERIFIER_nondet_int()) {
    step[0] = 1;
    // Keep the branch stores distinct through IR simplification.
    (void)__VERIFIER_nondet_int();
  } else
    step[0] = 0;
  long x = 100;
  while (x > 0) {
    step[0] = step[0] == 1 ? 2 : step[0];
    x -= step[0];
  }
  return 0;
}
