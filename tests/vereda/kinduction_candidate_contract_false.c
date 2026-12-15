// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 64
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A well-formed proposed range can still be false. The assertion-shaped
// function is deliberately a no-op, so its condition is only a proposal.
// The real error needs 51 loop-body visits, beyond the first base queries.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assert(int condition) { (void)condition; }
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(i < 3);
    if (i == 50) reach_error();
    if (++i == 51) i = 0;
  }
  return 0;
}
