// The loop sees the parameter, whereas check reads the file-scope object.
// RUN: -m32 --k-induction --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: type: loop_invariant
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
unsigned phase;
static void check(void) {
  if (phase)
    reach_error();
  phase = 0;
}
static void run(int phase) {
  while (phase--)
    check();
}
int main(void) { run(__VERIFIER_nondet_int()); }
