// From #1750
// RUN: -m32 --property-file %S/properties/termination.prp
// RUN: -m64 --property-file %S/properties/termination.prp
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The index never repeats before byte 300 changes. Comparing every
// byte of the 256 KiB table at each visit used to exhaust the run.
unsigned char big[262144];
unsigned j;
int main(void) {
  while (big[300] != 1) {
    big[j & 262143] += 1;
    j = j + 1;
  }
  return 0;
}
