// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT-NOT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^VERIFICATION FAILED$
int main(void) {
  unsigned x = 0;
  while (x < 2000) x += 2;
  return 0;
}
