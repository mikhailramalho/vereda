// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness - --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: type: loop_invariant
// EXPECT: value: .*value.*% 2ULL
// Start just below unsigned wraparound.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned value = 4294967294u;
  while (__VERIFIER_nondet_uint()) {
    if (value % 2u)
      reach_error();
    value += 2u;
  }
  return 0;
}
