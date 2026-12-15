// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 3
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Check preservation and exit for the puts/fputs counter bound.
// The state is arbitrary; observing a finite prefix would not prove this.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  unsigned step = __VERIFIER_nondet_uint() & 1u;
  __VERIFIER_assume(i <= 100u);
  if (i < 100u) {
    i += 2u * step;
    if (i > 100u) reach_error();
  } else if (i != 100u) {
    reach_error();
  }
  return 0;
}
