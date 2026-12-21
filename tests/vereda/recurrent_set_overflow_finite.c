// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^VERIFICATION FAILED$
int main(void) {
  unsigned char x = 254;
  while (x > 0) x = x + 2;
  return 0;
}
