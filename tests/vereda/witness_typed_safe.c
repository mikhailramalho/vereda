// Typed arithmetic guards of an imported witness must survive cancellation.
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/witness_typed_safe.yml
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/witness_typed_safe.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Imported 1 witness candidate
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned w = 0, x = 0;
  while (__VERIFIER_nondet_uint()) {
    w ^= 1U;
    x ^= 1U;
    if (x != (w & 1U))
      reach_error();
  }
  return 0;
}
