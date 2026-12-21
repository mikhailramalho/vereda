// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/do_witness_safe.yml
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/do_witness_safe.yml
// EXPECT: Imported 4 witness candidates
// EXPECT: Dropped loop invariant candidate witness entry 1 claim 3 at %do.body
// EXPECT: ^VERIFICATION SUCCESSFUL$

// The first do header sees i == 0. Only the trailing test can see i == 12.
// The witness includes a claim refuted on the first entry (i != 0).
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned x = 0;
  int i = 0;
  do {
    if (i % 5 == 2 && (x & 7u) != 0)
      reach_error();
    x = x * 3u + 8u;
    ++i;
  } while (i < 12 && __VERIFIER_nondet_uint());
  return 0;
}
