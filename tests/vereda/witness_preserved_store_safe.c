// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: type: loop_invariant
// EXPECT: value: .*value.*% 2ULL
// Branch stores must retain their state at the next loop header.
// Start just below unsigned wraparound.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned value;
int main(void) {
  value = 4294967294u;
  while (__VERIFIER_nondet_uint()) {
    if (value % 2u)
      reach_error();
    if (__VERIFIER_nondet_uint())
      value += 2u;
    else
      value += 4u;
  }
  return 0;
}
