// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
// The object-size comparison uses bytes, including the index's element scale.
int main(void) {
  int a[64];
  for (unsigned j = 0; j < 64; ++j) a[j] = 1;
  a[63] = 0;
  unsigned i = 0;
  while (a[i]) ++i;
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
