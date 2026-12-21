// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
int main(void) {
  unsigned x = 8;
  while (x >= 8) x = (x + 2) | 8u;
  return 0;
}
