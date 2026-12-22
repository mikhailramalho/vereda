// x stays even, but a havocked odd x gives a counterexample to the
// inductive step at every k (the xor and odd multiplier are invertible).
// The base case never closes the loop: the run is UNKNOWN and writes no witness.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Inductive step k = 4 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: entry_type
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 101)
      reach_error();
    x = 3 * (x ^ 2u);
  }
  return 0;
}
