// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
// The object is smaller than the modular counter's range.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[64];
  for (unsigned j = 0; j < sizeof a; ++j)
    a[j] = 1;
  a[63] = 0;
  unsigned i = __VERIFIER_nondet_uint() & 31;
  while (a[i]) ++i;
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
