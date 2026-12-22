// A syntactic path through an infeasible assumption cannot certify arrival.
// RUN: -m32 --k-induction --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: type: loop_invariant
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
unsigned phase;
int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n > 0);
  if (n < 0)
    while (__VERIFIER_nondet_int()) {
      if (phase)
        reach_error();
      phase = 0;
    }
}
