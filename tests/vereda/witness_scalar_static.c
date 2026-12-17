// The LLVM global for the static local has no C binding in main.
// RUN: -m32 --k-induction --max-k-step 1 --property unreach-call --witness -
// RUN: -m64 --incremental-bmc --max-k-step 1 --property unreach-call --witness -
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: type: loop_invariant
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void check(void) {
  static unsigned phase;
  if (phase)
    reach_error();
  phase = 0;
}
int main(void) {
  while (__VERIFIER_nondet_int())
    check();
}
