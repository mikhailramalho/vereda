// RUN: -m32 --k-induction --max-k-step 12 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 12 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
// As recurrence_safe.c, but the assertion fails once i reaches 6.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned i = 0, j = 5;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  if (j == 2 * i + 5 && i >= 6)
    reach_error();
}
