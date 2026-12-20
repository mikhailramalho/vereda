// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_safe.yml
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_safe.yml
// EXPECT: Imported 2 witness candidates
// EXPECT: Dropped loop invariant candidate witness
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned x = 0;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    if (i % 5 == 2 && (x & 7u) != 0)
      reach_error();
    x = x * 3u + 8u;
  }
  return 0;
}
