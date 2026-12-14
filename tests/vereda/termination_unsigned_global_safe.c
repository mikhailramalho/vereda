// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
static char bytes[64];
int main(void) {
  for (unsigned j = 0; j < sizeof bytes; ++j) bytes[j] = 1;
  bytes[63] = 0;
  unsigned i = __VERIFIER_nondet_uint() & 31;
  while (bytes[i]) ++i;
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
