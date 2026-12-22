// RUN: -m32 --k-induction --max-k-step 5 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 5 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate 2\*%\S+ \+ -1\*%\S+ in \[-5,-4\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: type: loop_invariant
// EXPECT: value: .*unsigned int.*unsigned long long
// EXPECT: format: c_expression
// i = {0,+,1} and j = {5,+,2}, so 2*i - j is -5 at every header, which no
// interval shows; SCEV's recurrences give it as a candidate.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned i = 0, j = 5;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  if (j != 2 * i + 5)
    reach_error();
}
