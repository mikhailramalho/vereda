// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_false.yml
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_false.yml
// EXPECT: Imported 2 witness candidates
// EXPECT: Dropped witness entry 1 claim 5: side effect
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate witness entry 1 claim 1 .*refuted
void reach_error(void) { __builtin_trap(); } unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = 0;
  for (unsigned i = 0; i < __VERIFIER_nondet_uint(); ++i) {
    if (i % 5 == 2 && (x & 7u) != 0)
      reach_error();
    x = x * 3u + 9u;
  }
  return 0;
}
