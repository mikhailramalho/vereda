// The initial comparison prunes the error. A conflicting back edge
// still invalidates the provisional constant at the loop header.
// RUN: -m32 --k-induction --max-k-step 1 --property unreach-call --witness -
// RUN: -m64 --incremental-bmc --max-k-step 1 --property unreach-call --witness -
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: type: loop_invariant
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
unsigned phase;
int main(void) {
  if (phase)
    reach_error();
  while (__VERIFIER_nondet_int())
    phase = 1;
}
