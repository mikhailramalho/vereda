// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
// Step two visits even offsets. The sentinel precedes the object boundary.
int main(void) {
  char a[64];
  for (unsigned j = 0; j < sizeof a; ++j) a[j] = 1;
  a[62] = 0;
  unsigned i = 0;
  while (a[i]) i += 2;
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
