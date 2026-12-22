// x = 6 - 2k satisfies the inductive step at every k, but the step never
// answers FALSE and its havocked model is never a witness. The violation
// witness comes from the base case, whose path starts at main.
// RUN: -m32 --k-induction --max-k-step 8 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 8 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: entry_type: "violation_sequence"
// EXPECT: type: "target"\n.*\n +location:\n.*\n +line: 19\n
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: invariant_set
// EXPECT-NOT: no witness
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 6)
      reach_error();
    x += 2;
  }
  return 0;
}
